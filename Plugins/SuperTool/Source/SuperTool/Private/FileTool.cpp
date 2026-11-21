#include "FileTool.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Modules/ModuleManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Engine/Texture2D.h"
#include "Rendering/Texture2DResource.h"
#include "Engine/TextureDefines.h"

static FString GetAbsolutePath(const FString& InPath)
{
    FString Trimmed = InPath.TrimStartAndEnd();
    if (Trimmed.IsEmpty())
    {
        return FPaths::ProjectDir();
    }

    if (!FPaths::IsRelative(Trimmed))
    {
        FPaths::NormalizeFilename(Trimmed);
        return Trimmed;
    }

    FString Combined = FPaths::Combine(FPaths::ProjectDir(), Trimmed);
    FPaths::NormalizeFilename(Combined);
    return Combined;
}


/*-----------------------------------------------------------
    图片加载
-----------------------------------------------------------*/

UTexture2D* UFileTool::LoadTextureFromFile(const FString& FilePath)
{
    if (!FPaths::FileExists(FilePath))
    {
        return nullptr;
    }

    TArray<uint8> FileData;
    if (!FFileHelper::LoadFileToArray(FileData, *FilePath))
    {
        return nullptr;
    }

    IImageWrapperModule& ImageModule =
        FModuleManager::LoadModuleChecked<IImageWrapperModule>("ImageWrapper");

    EImageFormat Format = ImageModule.DetectImageFormat(FileData.GetData(), FileData.Num());
    if (Format == EImageFormat::Invalid)
    {
        return nullptr;
    }

    TSharedPtr<IImageWrapper> Wrapper = ImageModule.CreateImageWrapper(Format);

    if (!Wrapper.IsValid())
    {
        return nullptr;
    }

    if (!Wrapper->SetCompressed(FileData.GetData(), FileData.Num()))
    {
        return nullptr;
    }

    TArray<uint8> RawData;

    if (!Wrapper->GetRaw(ERGBFormat::BGRA, 8, RawData))
    {
        return nullptr;
    }

    const int32 Width = Wrapper->GetWidth();
    const int32 Height = Wrapper->GetHeight();
    if (Width <= 0 || Height <= 0)
    {
        return nullptr;
    }

    UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
    if (!Texture)
    {
        return nullptr;
    }

    FTexturePlatformData* PlatformData = Texture->GetPlatformData();
    if (!PlatformData || PlatformData->Mips.Num() == 0)
    {
        return nullptr;
    }

    Texture->CompressionSettings = TC_VectorDisplacementmap;
    Texture->SRGB = true;
    Texture->NeverStream = true;
    Texture->SetFlags(RF_Transient);

    FTexture2DMipMap& Mip = PlatformData->Mips[0];
    const int64 ExpectedBytes = static_cast<int64>(Width) * static_cast<int64>(Height) * 4;
    if (RawData.Num() < ExpectedBytes)
    {
        return nullptr;
    }

    void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
    if (!Data)
    {
        Mip.BulkData.Unlock();
        return nullptr;
    }

    FMemory::Memcpy(Data, RawData.GetData(), ExpectedBytes);
    Mip.BulkData.Unlock();

    Texture->UpdateResource();

    return Texture;
}

bool UFileTool::SaveTextureToPNG(UTexture2D* Texture, const FString& FilePath)
{
    if (!Texture || FilePath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    FTexturePlatformData* PlatformData = Texture->GetPlatformData();
    if (!PlatformData || PlatformData->Mips.Num() == 0)
    {
        return false;
    }

    if (PlatformData->PixelFormat != PF_B8G8R8A8)
    {
        return false;
    }

    const FTexture2DMipMap& Mip = PlatformData->Mips[0];
    const int32 Width = Mip.SizeX;
    const int32 Height = Mip.SizeY;
    if (Width <= 0 || Height <= 0)
    {
        return false;
    }

    const int64 ExpectedBytes = static_cast<int64>(Width) * static_cast<int64>(Height) * 4;
    const void* RawPixels = Mip.BulkData.LockReadOnly();
    if (!RawPixels || Mip.BulkData.GetBulkDataSize() < ExpectedBytes)
    {
        Mip.BulkData.Unlock();
        return false;
    }

    TArray<uint8> PixelCopy;
    PixelCopy.SetNumUninitialized(static_cast<int32>(ExpectedBytes));
    FMemory::Memcpy(PixelCopy.GetData(), RawPixels, ExpectedBytes);
    Mip.BulkData.Unlock();

    IImageWrapperModule& ImageModule =
        FModuleManager::LoadModuleChecked<IImageWrapperModule>("ImageWrapper");
    TSharedPtr<IImageWrapper> PngWrapper = ImageModule.CreateImageWrapper(EImageFormat::PNG);
    if (!PngWrapper.IsValid())
    {
        return false;
    }

    if (!PngWrapper->SetRaw(PixelCopy.GetData(), PixelCopy.Num(), Width, Height, ERGBFormat::BGRA, 8))
    {
        return false;
    }

    const TArray64<uint8>& CompressedData = PngWrapper->GetCompressed(0);
    if (CompressedData.Num() == 0)
    {
        return false;
    }

    const FString FullPath = GetAbsolutePath(FilePath);
    const FString Directory = FPaths::GetPath(FullPath);
    if (!Directory.IsEmpty())
    {
        IFileManager::Get().MakeDirectory(*Directory, true);
    }

    return FFileHelper::SaveArrayToFile(CompressedData, *FullPath);
}


/*-----------------------------------------------------------
    单图加载
-----------------------------------------------------------*/

UTexture2D* UFileTool::LoadSingleExternalImageAsTexture(const FString& RelativeFilePath)
{
    const FString AbsoluteFilePath = GetAbsolutePath(RelativeFilePath);

    return LoadTextureFromFile(AbsoluteFilePath);
}


/*-----------------------------------------------------------
    批量图片
-----------------------------------------------------------*/

TArray<UTexture2D*> UFileTool::LoadAllExternalImages(const FString& RelativeFolder)
{
    TArray<UTexture2D*> Textures;

    const FString Folder = GetAbsolutePath(RelativeFolder);

    TArray<FString> ImagePaths;

    const TArray<FString> Extensions =
    {
        TEXT("*.png"),
        TEXT("*.jpg"),
        TEXT("*.jpeg")
    };

    for (const FString& Ext : Extensions)
    {
        TArray<FString> Temp;

        IFileManager::Get().FindFilesRecursive(
            Temp,
            *Folder,
            *Ext,
            true,
            false
        );

        ImagePaths.Append(Temp);
    }

    ImagePaths.Sort();

    for (const FString& File : ImagePaths)
    {
        if (UTexture2D* Tex = LoadTextureFromFile(File))
        {
            Textures.Add(Tex);
        }
    }

    return Textures;
}


/*-----------------------------------------------------------
    读取TXT
-----------------------------------------------------------*/

FString UFileTool::ReadText(const FString& Path)
{
    FString Result;

    const FString FullPath = GetAbsolutePath(Path);

    if (FPaths::FileExists(FullPath))
    {
        FFileHelper::LoadFileToString(Result, *FullPath);
    }

    return Result;
}

bool UFileTool::WriteText(const FString& Path, const FString& Content, bool bAppend)
{
    if (Path.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullPath = GetAbsolutePath(Path);
    const FString Directory = FPaths::GetPath(FullPath);
    if (!Directory.IsEmpty())
    {
        IFileManager::Get().MakeDirectory(*Directory, true);
    }

    const uint32 WriteFlags = bAppend ? FILEWRITE_Append : FILEWRITE_None;
    return FFileHelper::SaveStringToFile(
        Content,
        *FullPath,
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
        &IFileManager::Get(),
        WriteFlags
    );
}

bool UFileTool::DoesFileExist(const FString& Path)
{
    if (Path.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullPath = GetAbsolutePath(Path);
    return FPaths::FileExists(FullPath);
}

TArray<FString> UFileTool::ListFilesInFolder(const FString& FolderPath, const FString& ExtensionFilter, bool bRecursive)
{
    TArray<FString> Files;
    const FString Folder = GetAbsolutePath(FolderPath);

    if (!IFileManager::Get().DirectoryExists(*Folder))
    {
        return Files;
    }

    FString Filter = ExtensionFilter.TrimStartAndEnd();
    if (Filter.IsEmpty())
    {
        Filter = TEXT("*");
    }

    if (bRecursive)
    {
        IFileManager::Get().FindFilesRecursive(Files, *Folder, *Filter, true, false);
    }
    else
    {
        TArray<FString> LocalNames;
        const FString SearchPattern = FPaths::Combine(Folder, Filter);
        IFileManager::Get().FindFiles(LocalNames, *SearchPattern, true, false);
        Files.Reserve(LocalNames.Num());
        for (const FString& Name : LocalNames)
        {
            Files.Add(FPaths::Combine(Folder, Name));
        }
    }

    Files.Sort();
    return Files;
}


/*-----------------------------------------------------------
    批量TXT
-----------------------------------------------------------*/

TArray<FString> UFileTool::LoadAllExternalTexts(const FString& RelativeFolder)
{
    TArray<FString> Texts;

    const FString Folder = GetAbsolutePath(RelativeFolder);

    TArray<FString> TxtPaths;

    IFileManager::Get().FindFilesRecursive(
        TxtPaths,
        *Folder,
        TEXT("*.txt"),
        true,
        false
    );

    TxtPaths.Sort();

    for (const FString& File : TxtPaths)
    {
        FString Content;

        if (FFileHelper::LoadFileToString(Content, *File))
        {
            Texts.Add(Content);
        }
    }

    return Texts;
}


/*-----------------------------------------------------------
    图片 + 文本
-----------------------------------------------------------*/

TArray<FDataStructure> UFileTool::LoadAllExternalImagesAndTexts(const FString& RelativeFolder)
{
    TArray<FDataStructure> DataStructures;

    const FString Folder = GetAbsolutePath(RelativeFolder);

    TMap<FString, UTexture2D*> ImageMap;
    TMap<FString, FString> TextMap;

    /* 图片 */

    TArray<FString> ImagePaths;

    const TArray<FString> Extensions =
    {
        TEXT("*.png"),
        TEXT("*.jpg"),
        TEXT("*.jpeg")
    };

    for (const FString& Ext : Extensions)
    {
        TArray<FString> Temp;

        IFileManager::Get().FindFilesRecursive(
            Temp,
            *Folder,
            *Ext,
            true,
            false
        );

        ImagePaths.Append(Temp);
    }

    for (const FString& Path : ImagePaths)
    {
        FString Name = FPaths::GetBaseFilename(Path);

        if (UTexture2D* Tex = LoadTextureFromFile(Path))
        {
            ImageMap.Add(Name, Tex);
        }
    }

    /* 文本 */

    TArray<FString> TxtPaths;

    IFileManager::Get().FindFilesRecursive(
        TxtPaths,
        *Folder,
        TEXT("*.txt"),
        true,
        false
    );

    for (const FString& Path : TxtPaths)
    {
        FString Name = FPaths::GetBaseFilename(Path);

        FString Content;

        if (FFileHelper::LoadFileToString(Content, *Path))
        {
            TextMap.Add(Name, Content);
        }
    }

    /* 合并 */

    TSet<FString> AllKeys;

    ImageMap.GetKeys(AllKeys);
    TextMap.GetKeys(AllKeys);

    TArray<FString> SortedKeys = AllKeys.Array();
    SortedKeys.Sort();

    for (const FString& Key : SortedKeys)
    {
        FDataStructure Entry;

        Entry.Title = Key;
        Entry.Content = TextMap.FindRef(Key);
        Entry.Image = ImageMap.FindRef(Key);

        DataStructures.Add(Entry);
    }

    return DataStructures;
}