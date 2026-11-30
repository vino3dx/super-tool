#include "FileTool.h"
#include "SuperToolCompat.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Modules/ModuleManager.h"
#include "Async/Async.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "Engine/TextureDefines.h"
#include "Sound/SoundWaveProcedural.h"
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericWindow.h"

#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 1, 0)
#include "ImageCore.h"
#endif

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include <shobjidl.h>
#include "Windows/HideWindowsPlatformTypes.h"
#ifdef DELETE
#undef DELETE
#endif
#endif

DEFINE_LOG_CATEGORY_STATIC(LogSuperToolFile, Log, All);

namespace SuperToolFileInternal
{
    static FString ResolvePath(const FString& InPath)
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

    static bool DecodeImageBytesToBGRA(
        IImageWrapperModule& ImageModule,
        const TArray<uint8>& FileData,
        int32& OutWidth,
        int32& OutHeight,
        TArray64<uint8>& OutBGRA)
    {
        OutWidth = 0;
        OutHeight = 0;
        OutBGRA.Reset();

        if (FileData.Num() == 0)
        {
            return false;
        }

#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 1, 0)
        // UE 5.1+ 优先使用 FImage / DecompressImage，替代已弃用的 IImageWrapper::GetRaw(Format, BitDepth, ...)
        FImage DecodedImage;
        if (!ImageModule.DecompressImage(FileData.GetData(), FileData.Num(), DecodedImage))
        {
            return false;
        }

        if (DecodedImage.SizeX <= 0 || DecodedImage.SizeY <= 0)
        {
            return false;
        }

        if (DecodedImage.Format != ERawImageFormat::BGRA8 || DecodedImage.GammaSpace != EGammaSpace::sRGB)
        {
            DecodedImage.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
        }

        OutWidth = DecodedImage.SizeX;
        OutHeight = DecodedImage.SizeY;
        OutBGRA = MoveTemp(DecodedImage.RawData);
#else
        // UE 5.0.x 兼容实现
        EImageFormat Format = ImageModule.DetectImageFormat(FileData.GetData(), FileData.Num());
        if (Format == EImageFormat::Invalid)
        {
            return false;
        }

        TSharedPtr<IImageWrapper> Wrapper = ImageModule.CreateImageWrapper(Format);
        if (!Wrapper.IsValid())
        {
            return false;
        }

        if (!Wrapper->SetCompressed(FileData.GetData(), FileData.Num()))
        {
            return false;
        }

        if (!Wrapper->GetRaw(ERGBFormat::BGRA, 8, OutBGRA))
        {
            return false;
        }

        OutWidth = Wrapper->GetWidth();
        OutHeight = Wrapper->GetHeight();
#endif

        const int64 ExpectedBytes = static_cast<int64>(OutWidth) * static_cast<int64>(OutHeight) * 4;
        return OutWidth > 0 && OutHeight > 0 && OutBGRA.Num() >= ExpectedBytes;
    }

    static UTexture2D* CreateTransientTextureFromBGRA(int32 Width, int32 Height, const uint8* BGRAData, int64 DataBytes)
    {
        const int64 ExpectedBytes = static_cast<int64>(Width) * static_cast<int64>(Height) * 4;
        if (Width <= 0 || Height <= 0 || !BGRAData || DataBytes < ExpectedBytes)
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
        void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
        if (!Data)
        {
            Mip.BulkData.Unlock();
            return nullptr;
        }

        FMemory::Memcpy(Data, BGRAData, ExpectedBytes);
        Mip.BulkData.Unlock();

        Texture->UpdateResource();
        return Texture;
    }

    static bool EncodeBGRAToImage(
        IImageWrapperModule& ImageModule,
        void* BGRAData,
        int64 DataBytes,
        int32 Width,
        int32 Height,
        EImageFormat Format,
        bool bSRGB,
        int32 Quality,
        TArray64<uint8>& OutCompressed)
    {
        OutCompressed.Reset();
        if (!BGRAData || Width <= 0 || Height <= 0 || DataBytes < static_cast<int64>(Width) * static_cast<int64>(Height) * 4)
        {
            return false;
        }

#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 1, 0)
        const EGammaSpace GammaSpace = bSRGB ? EGammaSpace::sRGB : EGammaSpace::Linear;
        const FImageView ImageView(BGRAData, Width, Height, 1, ERawImageFormat::BGRA8, GammaSpace);
        return ImageModule.CompressImage(OutCompressed, Format, ImageView, Quality) && OutCompressed.Num() > 0;
#else
        TSharedPtr<IImageWrapper> Wrapper = ImageModule.CreateImageWrapper(Format);
        if (!Wrapper.IsValid())
        {
            return false;
        }

        if (!Wrapper->SetRaw(BGRAData, DataBytes, Width, Height, ERGBFormat::BGRA, 8))
        {
            return false;
        }

        OutCompressed = Wrapper->GetCompressed(Quality);
        return OutCompressed.Num() > 0;
#endif
    }

#if PLATFORM_WINDOWS
    static HWND GetParentWindowHandle()
    {
        if (GEngine && GEngine->GameViewport)
        {
            const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
            if (Window.IsValid())
            {
                const TSharedPtr<FGenericWindow> NativeWindow = Window->GetNativeWindow();
                if (NativeWindow.IsValid())
                {
                    return static_cast<HWND>(NativeWindow->GetOSWindowHandle());
                }
            }
        }
        return nullptr;
    }

    struct FDialogFilterPair
    {
        FString Name;
        FString Spec;
    };

    static void ParseFileTypeFilters(const FString& FileTypes, TArray<FDialogFilterPair>& OutPairs)
    {
        OutPairs.Reset();
        const FString Trimmed = FileTypes.TrimStartAndEnd();
        if (!Trimmed.IsEmpty())
        {
            TArray<FString> Tokens;
            Trimmed.ParseIntoArray(Tokens, TEXT("|"), false);
            for (int32 i = 0; i + 1 < Tokens.Num(); i += 2)
            {
                FString Name = Tokens[i].TrimStartAndEnd();
                FString Spec = Tokens[i + 1].TrimStartAndEnd();
                if (!Name.IsEmpty() && !Spec.IsEmpty())
                {
                    OutPairs.Add({ MoveTemp(Name), MoveTemp(Spec) });
                }
            }
        }

        if (OutPairs.Num() == 0)
        {
            OutPairs.Add({ TEXT("All Files (*.*)"), TEXT("*.*") });
        }
    }

    static FString ExtractDefaultExtension(const TArray<FDialogFilterPair>& Filters)
    {
        for (const FDialogFilterPair& Filter : Filters)
        {
            TArray<FString> Patterns;
            Filter.Spec.ParseIntoArray(Patterns, TEXT(";"), true);
            for (FString Pattern : Patterns)
            {
                Pattern.TrimStartAndEndInline();
                if (Pattern.StartsWith(TEXT("*.")))
                {
                    Pattern.RightChopInline(2);
                }
                else if (Pattern.StartsWith(TEXT(".")))
                {
                    Pattern.RightChopInline(1);
                }
                if (!Pattern.IsEmpty() && !Pattern.Contains(TEXT("*")) && !Pattern.Contains(TEXT("?")))
                {
                    return Pattern;
                }
            }
        }
        return FString();
    }

    static void ApplyDialogDefaultFolder(IFileDialog* Dialog, const FString& DefaultPath)
    {
        if (!Dialog || DefaultPath.TrimStartAndEnd().IsEmpty())
        {
            return;
        }

        FString ResolvedDir = ResolvePath(DefaultPath);
        if (!IFileManager::Get().DirectoryExists(*ResolvedDir))
        {
            ResolvedDir = FPaths::GetPath(ResolvedDir);
        }
        if (ResolvedDir.IsEmpty() || !IFileManager::Get().DirectoryExists(*ResolvedDir))
        {
            return;
        }

        FString FullDir = FPaths::ConvertRelativePathToFull(ResolvedDir);
        FPaths::MakePlatformFilename(FullDir);

        IShellItem* FolderItem = nullptr;
        if (SUCCEEDED(::SHCreateItemFromParsingName(*FullDir, nullptr, IID_PPV_ARGS(&FolderItem))) && FolderItem)
        {
            Dialog->SetFolder(FolderItem);
            FolderItem->Release();
        }
    }
#endif
}

static FString GetAbsolutePath(const FString& InPath)
{
    return SuperToolFileInternal::ResolvePath(InPath);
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

    int32 Width = 0;
    int32 Height = 0;
    TArray64<uint8> RawData;
    if (!SuperToolFileInternal::DecodeImageBytesToBGRA(ImageModule, FileData, Width, Height, RawData))
    {
        return nullptr;
    }

    return SuperToolFileInternal::CreateTransientTextureFromBGRA(Width, Height, RawData.GetData(), RawData.Num());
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

    TArray64<uint8> CompressedData;
    if (!SuperToolFileInternal::EncodeBGRAToImage(
        ImageModule,
        PixelCopy.GetData(),
        PixelCopy.Num(),
        Width,
        Height,
        EImageFormat::PNG,
        Texture->SRGB != 0,
        0,
        CompressedData))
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


/*-----------------------------------------------------------
    RenderTarget 导出图片
-----------------------------------------------------------*/

bool UFileTool::SaveRenderTargetToImage(UTextureRenderTarget2D* RenderTarget, const FString& FilePath, bool bForceOpaqueAlpha, int32 Quality)
{
    if (!RenderTarget || FilePath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    FTextureRenderTargetResource* RTResource = RenderTarget->GameThread_GetRenderTargetResource();
    if (!RTResource)
    {
        UE_LOG(LogSuperToolFile, Warning, TEXT("RenderTarget 资源不可用 / RenderTarget resource is not available."));
        return false;
    }

    const int32 Width = RenderTarget->SizeX;
    const int32 Height = RenderTarget->SizeY;
    if (Width <= 0 || Height <= 0)
    {
        return false;
    }

    TArray<FColor> SurfData;
    FReadSurfaceDataFlags ReadFlags(RCM_UNorm);
    if (!RTResource->ReadPixels(SurfData, ReadFlags))
    {
        UE_LOG(LogSuperToolFile, Warning, TEXT("读取 RenderTarget 像素失败 / Failed to read pixels from RenderTarget."));
        return false;
    }

    if (SurfData.Num() < Width * Height)
    {
        return false;
    }

    if (bForceOpaqueAlpha)
    {
        for (FColor& Pixel : SurfData)
        {
            Pixel.A = 255;
        }
    }

    const FString FullPath = GetAbsolutePath(FilePath);
    const FString Extension = FPaths::GetExtension(FullPath).ToLower();
    const bool bIsJpeg = (Extension == TEXT("jpg") || Extension == TEXT("jpeg"));
    const EImageFormat TargetFormat = bIsJpeg ? EImageFormat::JPEG : EImageFormat::PNG;
    const int32 EffectiveQuality = bIsJpeg ? FMath::Clamp(Quality, 1, 100) : 0;

    IImageWrapperModule& ImageModule =
        FModuleManager::LoadModuleChecked<IImageWrapperModule>("ImageWrapper");

    TArray64<uint8> CompressedData;
    if (!SuperToolFileInternal::EncodeBGRAToImage(
        ImageModule,
        SurfData.GetData(),
        static_cast<int64>(SurfData.Num()) * sizeof(FColor),
        Width,
        Height,
        TargetFormat,
        true,
        EffectiveQuality,
        CompressedData))
    {
        UE_LOG(LogSuperToolFile, Warning, TEXT("编码 RenderTarget 图片失败 / Failed to encode RenderTarget image."));
        return false;
    }

    const FString Directory = FPaths::GetPath(FullPath);
    if (!Directory.IsEmpty())
    {
        IFileManager::Get().MakeDirectory(*Directory, true);
    }

    return FFileHelper::SaveArrayToFile(CompressedData, *FullPath);
}


/*-----------------------------------------------------------
    Windows 原生文件 / 文件夹对话框
-----------------------------------------------------------*/

bool UFileTool::OpenFileDialog(
    const FString& DialogTitle,
    const FString& DefaultPath,
    const FString& FileTypes,
    bool bAllowMultiple,
    TArray<FString>& OutFilePaths)
{
    OutFilePaths.Reset();

#if PLATFORM_WINDOWS
    const HRESULT HrInit = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool bNeedUninit = SUCCEEDED(HrInit);
    if (FAILED(HrInit) && HrInit != RPC_E_CHANGED_MODE)
    {
        return false;
    }

    bool bResult = false;
    IFileOpenDialog* Dialog = nullptr;
    if (SUCCEEDED(::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Dialog))) && Dialog)
    {
        DWORD Options = 0;
        if (SUCCEEDED(Dialog->GetOptions(&Options)))
        {
            Options |= FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST;
            if (bAllowMultiple)
            {
                Options |= FOS_ALLOWMULTISELECT;
            }
            Dialog->SetOptions(Options);
        }

        if (!DialogTitle.IsEmpty())
        {
            Dialog->SetTitle(*DialogTitle);
        }

        SuperToolFileInternal::ApplyDialogDefaultFolder(Dialog, DefaultPath);

        TArray<SuperToolFileInternal::FDialogFilterPair> FilterPairs;
        SuperToolFileInternal::ParseFileTypeFilters(FileTypes, FilterPairs);
        TArray<COMDLG_FILTERSPEC> ComFilters;
        ComFilters.Reserve(FilterPairs.Num());
        for (const SuperToolFileInternal::FDialogFilterPair& Pair : FilterPairs)
        {
            ComFilters.Add({ *Pair.Name, *Pair.Spec });
        }
        Dialog->SetFileTypes(static_cast<UINT>(ComFilters.Num()), ComFilters.GetData());
        Dialog->SetFileTypeIndex(1);

        if (SUCCEEDED(Dialog->Show(SuperToolFileInternal::GetParentWindowHandle())))
        {
            IShellItemArray* Items = nullptr;
            if (SUCCEEDED(Dialog->GetResults(&Items)) && Items)
            {
                DWORD Count = 0;
                if (SUCCEEDED(Items->GetCount(&Count)))
                {
                    OutFilePaths.Reserve(static_cast<int32>(Count));
                    for (DWORD Index = 0; Index < Count; ++Index)
                    {
                        IShellItem* Item = nullptr;
                        if (SUCCEEDED(Items->GetItemAt(Index, &Item)) && Item)
                        {
                            PWSTR RawPath = nullptr;
                            if (SUCCEEDED(Item->GetDisplayName(SIGDN_FILESYSPATH, &RawPath)) && RawPath)
                            {
                                FString Selected(RawPath);
                                FPaths::NormalizeFilename(Selected);
                                OutFilePaths.Add(MoveTemp(Selected));
                                ::CoTaskMemFree(RawPath);
                            }
                            Item->Release();
                        }
                    }
                }
                Items->Release();
            }

            bResult = OutFilePaths.Num() > 0;
        }

        Dialog->Release();
    }

    if (bNeedUninit)
    {
        ::CoUninitialize();
    }

    return bResult;
#else
    return false;
#endif
}

bool UFileTool::SaveFileDialog(
    const FString& DialogTitle,
    const FString& DefaultPath,
    const FString& DefaultFileName,
    const FString& FileTypes,
    FString& OutFilePath)
{
    OutFilePath.Empty();

#if PLATFORM_WINDOWS
    const HRESULT HrInit = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool bNeedUninit = SUCCEEDED(HrInit);
    if (FAILED(HrInit) && HrInit != RPC_E_CHANGED_MODE)
    {
        return false;
    }

    bool bResult = false;
    IFileSaveDialog* Dialog = nullptr;
    if (SUCCEEDED(::CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Dialog))) && Dialog)
    {
        DWORD Options = 0;
        if (SUCCEEDED(Dialog->GetOptions(&Options)))
        {
            Options |= FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST;
            Dialog->SetOptions(Options);
        }

        if (!DialogTitle.IsEmpty())
        {
            Dialog->SetTitle(*DialogTitle);
        }

        if (!DefaultFileName.IsEmpty())
        {
            Dialog->SetFileName(*DefaultFileName);
        }

        SuperToolFileInternal::ApplyDialogDefaultFolder(Dialog, DefaultPath);

        TArray<SuperToolFileInternal::FDialogFilterPair> FilterPairs;
        SuperToolFileInternal::ParseFileTypeFilters(FileTypes, FilterPairs);
        TArray<COMDLG_FILTERSPEC> ComFilters;
        ComFilters.Reserve(FilterPairs.Num());
        for (const SuperToolFileInternal::FDialogFilterPair& Pair : FilterPairs)
        {
            ComFilters.Add({ *Pair.Name, *Pair.Spec });
        }
        Dialog->SetFileTypes(static_cast<UINT>(ComFilters.Num()), ComFilters.GetData());
        Dialog->SetFileTypeIndex(1);

        const FString DefaultExt = SuperToolFileInternal::ExtractDefaultExtension(FilterPairs);
        if (!DefaultExt.IsEmpty())
        {
            Dialog->SetDefaultExtension(*DefaultExt);
        }

        if (SUCCEEDED(Dialog->Show(SuperToolFileInternal::GetParentWindowHandle())))
        {
            IShellItem* Item = nullptr;
            if (SUCCEEDED(Dialog->GetResult(&Item)) && Item)
            {
                PWSTR RawPath = nullptr;
                if (SUCCEEDED(Item->GetDisplayName(SIGDN_FILESYSPATH, &RawPath)) && RawPath)
                {
                    OutFilePath = FString(RawPath);
                    FPaths::NormalizeFilename(OutFilePath);
                    ::CoTaskMemFree(RawPath);
                    bResult = !OutFilePath.IsEmpty();
                }
                Item->Release();
            }
        }

        Dialog->Release();
    }

    if (bNeedUninit)
    {
        ::CoUninitialize();
    }

    return bResult;
#else
    return false;
#endif
}

bool UFileTool::OpenFolderDialog(
    const FString& DialogTitle,
    const FString& DefaultPath,
    FString& OutFolderPath)
{
    OutFolderPath.Empty();

#if PLATFORM_WINDOWS
    const HRESULT HrInit = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool bNeedUninit = SUCCEEDED(HrInit);
    if (FAILED(HrInit) && HrInit != RPC_E_CHANGED_MODE)
    {
        return false;
    }

    bool bResult = false;
    IFileOpenDialog* Dialog = nullptr;
    if (SUCCEEDED(::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Dialog))) && Dialog)
    {
        DWORD Options = 0;
        if (SUCCEEDED(Dialog->GetOptions(&Options)))
        {
            Options |= FOS_FORCEFILESYSTEM | FOS_PICKFOLDERS | FOS_PATHMUSTEXIST;
            Dialog->SetOptions(Options);
        }

        if (!DialogTitle.IsEmpty())
        {
            Dialog->SetTitle(*DialogTitle);
        }

        SuperToolFileInternal::ApplyDialogDefaultFolder(Dialog, DefaultPath);

        if (SUCCEEDED(Dialog->Show(SuperToolFileInternal::GetParentWindowHandle())))
        {
            IShellItem* Item = nullptr;
            if (SUCCEEDED(Dialog->GetResult(&Item)) && Item)
            {
                PWSTR RawPath = nullptr;
                if (SUCCEEDED(Item->GetDisplayName(SIGDN_FILESYSPATH, &RawPath)) && RawPath)
                {
                    OutFolderPath = FString(RawPath);
                    FPaths::NormalizeDirectoryName(OutFolderPath);
                    ::CoTaskMemFree(RawPath);
                    bResult = !OutFolderPath.IsEmpty();
                }
                Item->Release();
            }
        }

        Dialog->Release();
    }

    if (bNeedUninit)
    {
        ::CoUninitialize();
    }

    return bResult;
#else
    return false;
#endif
}


/*-----------------------------------------------------------
    完整文件 / 目录操作与二进制读写
-----------------------------------------------------------*/

bool UFileTool::CopyExternalFile(const FString& SourcePath, const FString& DestPath, bool bOverwrite)
{
    if (SourcePath.TrimStartAndEnd().IsEmpty() || DestPath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullSource = GetAbsolutePath(SourcePath);
    const FString FullDest = GetAbsolutePath(DestPath);
    if (!FPaths::FileExists(FullSource))
    {
        return false;
    }

    const FString DestDir = FPaths::GetPath(FullDest);
    if (!DestDir.IsEmpty())
    {
        IFileManager::Get().MakeDirectory(*DestDir, true);
    }

    return IFileManager::Get().Copy(*FullDest, *FullSource, bOverwrite) == COPY_OK;
}

bool UFileTool::MoveExternalFile(const FString& SourcePath, const FString& DestPath, bool bOverwrite)
{
    if (SourcePath.TrimStartAndEnd().IsEmpty() || DestPath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullSource = GetAbsolutePath(SourcePath);
    const FString FullDest = GetAbsolutePath(DestPath);
    if (!FPaths::FileExists(FullSource))
    {
        return false;
    }

    const FString DestDir = FPaths::GetPath(FullDest);
    if (!DestDir.IsEmpty())
    {
        IFileManager::Get().MakeDirectory(*DestDir, true);
    }

    return IFileManager::Get().Move(*FullDest, *FullSource, bOverwrite);
}

bool UFileTool::DeleteExternalFile(const FString& FilePath)
{
    if (FilePath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullPath = GetAbsolutePath(FilePath);
    if (!FPaths::FileExists(FullPath))
    {
        return false;
    }

    return IFileManager::Get().Delete(*FullPath, false, true);
}

bool UFileTool::CreateFolder(const FString& FolderPath)
{
    if (FolderPath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullPath = GetAbsolutePath(FolderPath);
    return IFileManager::Get().MakeDirectory(*FullPath, true);
}

bool UFileTool::DeleteFolder(const FString& FolderPath, bool bRecursive)
{
    if (FolderPath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullPath = GetAbsolutePath(FolderPath);
    if (!IFileManager::Get().DirectoryExists(*FullPath))
    {
        return false;
    }

    return IFileManager::Get().DeleteDirectory(*FullPath, false, bRecursive);
}

bool UFileTool::DoesFolderExist(const FString& FolderPath)
{
    if (FolderPath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullPath = GetAbsolutePath(FolderPath);
    return IFileManager::Get().DirectoryExists(*FullPath);
}

int64 UFileTool::GetExternalFileSize(const FString& FilePath)
{
    if (FilePath.TrimStartAndEnd().IsEmpty())
    {
        return -1;
    }

    const FString FullPath = GetAbsolutePath(FilePath);
    return IFileManager::Get().FileSize(*FullPath);
}

FDateTime UFileTool::GetExternalFileModifiedTime(const FString& FilePath, bool& bFound)
{
    bFound = false;
    if (FilePath.TrimStartAndEnd().IsEmpty())
    {
        return FDateTime::MinValue();
    }

    const FString FullPath = GetAbsolutePath(FilePath);
    if (!FPaths::FileExists(FullPath))
    {
        return FDateTime::MinValue();
    }

    const FDateTime Timestamp = IFileManager::Get().GetTimeStamp(*FullPath);
    if (Timestamp == FDateTime::MinValue())
    {
        return FDateTime::MinValue();
    }

    bFound = true;
    return Timestamp;
}

bool UFileTool::ReadFileBytes(const FString& FilePath, TArray<uint8>& OutBytes)
{
    OutBytes.Reset();
    if (FilePath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullPath = GetAbsolutePath(FilePath);
    if (!FPaths::FileExists(FullPath))
    {
        return false;
    }

    return FFileHelper::LoadFileToArray(OutBytes, *FullPath);
}

bool UFileTool::WriteFileBytes(const FString& FilePath, const TArray<uint8>& Bytes)
{
    if (FilePath.TrimStartAndEnd().IsEmpty())
    {
        return false;
    }

    const FString FullPath = GetAbsolutePath(FilePath);
    const FString Directory = FPaths::GetPath(FullPath);
    if (!Directory.IsEmpty())
    {
        IFileManager::Get().MakeDirectory(*Directory, true);
    }

    return FFileHelper::SaveArrayToFile(Bytes, *FullPath);
}

USoundWave* UFileTool::LoadWavFromFile(const FString& FilePath, float& OutDuration, FString& OutError)
{
    OutDuration = 0.0f;
    OutError.Reset();

    if (FilePath.TrimStartAndEnd().IsEmpty())
    {
        OutError = TEXT("WAV 文件路径为空 / WAV file path is empty.");
        return nullptr;
    }

    const FString FullPath = GetAbsolutePath(FilePath);
    if (!FPaths::FileExists(FullPath))
    {
        OutError = FString::Printf(TEXT("WAV 文件不存在：%s / WAV file not found: %s"), *FullPath, *FullPath);
        return nullptr;
    }

    TArray<uint8> FileData;
    if (!FFileHelper::LoadFileToArray(FileData, *FullPath) || FileData.Num() < 44)
    {
        OutError = FString::Printf(TEXT("读取 WAV 文件失败或文件过小：%s / Failed to read WAV file or file too small: %s"), *FullPath, *FullPath);
        return nullptr;
    }

    const uint8* Ptr = FileData.GetData();
    const int32 TotalSize = FileData.Num();

    auto ReadU16 = [&](int32 Offset) -> uint16
    {
        return static_cast<uint16>(Ptr[Offset]) | (static_cast<uint16>(Ptr[Offset + 1]) << 8);
    };
    auto ReadU32 = [&](int32 Offset) -> uint32
    {
        return static_cast<uint32>(Ptr[Offset])
            | (static_cast<uint32>(Ptr[Offset + 1]) << 8)
            | (static_cast<uint32>(Ptr[Offset + 2]) << 16)
            | (static_cast<uint32>(Ptr[Offset + 3]) << 24);
    };
    auto MatchTag = [&](int32 Offset, const char Tag[4]) -> bool
    {
        return Offset + 4 <= TotalSize
            && Ptr[Offset] == static_cast<uint8>(Tag[0])
            && Ptr[Offset + 1] == static_cast<uint8>(Tag[1])
            && Ptr[Offset + 2] == static_cast<uint8>(Tag[2])
            && Ptr[Offset + 3] == static_cast<uint8>(Tag[3]);
    };

    if (!MatchTag(0, "RIFF") || !MatchTag(8, "WAVE"))
    {
        OutError = TEXT("不是有效的 RIFF/WAVE 文件 / Not a valid RIFF/WAVE file.");
        return nullptr;
    }

    bool bHasFmt = false;
    bool bHasData = false;
    uint16 AudioFormat = 0;
    uint16 NumChannels = 0;
    uint32 SampleRate = 0;
    uint16 BitsPerSample = 0;
    int32 DataOffset = 0;
    int32 DataSize = 0;

    int32 Cursor = 12;
    while (Cursor + 8 <= TotalSize)
    {
        const uint32 ChunkSize = ReadU32(Cursor + 4);
        const int32 ChunkDataStart = Cursor + 8;

        if (ChunkDataStart > TotalSize)
        {
            break;
        }

        const int32 SafeChunkSize = FMath::Min<int32>(static_cast<int32>(ChunkSize), TotalSize - ChunkDataStart);

        if (MatchTag(Cursor, "fmt ") && SafeChunkSize >= 16)
        {
            AudioFormat = ReadU16(ChunkDataStart);
            NumChannels = ReadU16(ChunkDataStart + 2);
            SampleRate = ReadU32(ChunkDataStart + 4);
            BitsPerSample = ReadU16(ChunkDataStart + 14);

            // WAVE_FORMAT_EXTENSIBLE (0xFFFE): 子格式位于偏移 24 处的前 2 字节（1=PCM, 3=IEEE Float）
            if (AudioFormat == 0xFFFE && SafeChunkSize >= 26)
            {
                AudioFormat = ReadU16(ChunkDataStart + 24);
            }
            bHasFmt = true;
        }
        else if (MatchTag(Cursor, "data"))
        {
            DataOffset = ChunkDataStart;
            DataSize = SafeChunkSize;
            bHasData = true;
        }

        if (bHasFmt && bHasData)
        {
            break;
        }

        // RIFF 块按 2 字节对齐
        const uint64 NextCursor = static_cast<uint64>(ChunkDataStart) + static_cast<uint64>(ChunkSize) + (ChunkSize & 1U);
        if (NextCursor > static_cast<uint64>(TotalSize) || NextCursor <= static_cast<uint64>(Cursor))
        {
            break;
        }
        Cursor = static_cast<int32>(NextCursor);
    }

    if (!bHasFmt || !bHasData || DataSize <= 0 || NumChannels == 0 || NumChannels > 8 || SampleRate == 0)
    {
        OutError = TEXT("WAV 文件缺少有效的 fmt/data 块或音频参数无效 / WAV file is missing valid fmt/data chunks or has invalid audio parameters.");
        return nullptr;
    }

    // 统一转换为 16-bit Signed PCM 供 USoundWaveProcedural 播放
    TArray<uint8> PCM16Bytes;
    const uint8* Src = Ptr + DataOffset;

    if (AudioFormat == 1 && BitsPerSample == 16)
    {
        const int32 AlignedSize = DataSize & ~1;
        PCM16Bytes.SetNumUninitialized(AlignedSize);
        FMemory::Memcpy(PCM16Bytes.GetData(), Src, AlignedSize);
    }
    else if (AudioFormat == 1 && BitsPerSample == 8)
    {
        PCM16Bytes.SetNumUninitialized(DataSize * 2);
        int16* Dst = reinterpret_cast<int16*>(PCM16Bytes.GetData());
        for (int32 I = 0; I < DataSize; ++I)
        {
            Dst[I] = static_cast<int16>((static_cast<int32>(Src[I]) - 128) << 8);
        }
    }
    else if (AudioFormat == 1 && BitsPerSample == 24)
    {
        const int32 SampleCount = DataSize / 3;
        PCM16Bytes.SetNumUninitialized(SampleCount * 2);
        int16* Dst = reinterpret_cast<int16*>(PCM16Bytes.GetData());
        for (int32 I = 0; I < SampleCount; ++I)
        {
            const int32 Base = I * 3;
            Dst[I] = static_cast<int16>(static_cast<uint16>(Src[Base + 1]) | (static_cast<uint16>(Src[Base + 2]) << 8));
        }
    }
    else if (AudioFormat == 3 && BitsPerSample == 32)
    {
        const int32 SampleCount = DataSize / 4;
        PCM16Bytes.SetNumUninitialized(SampleCount * 2);
        int16* Dst = reinterpret_cast<int16*>(PCM16Bytes.GetData());
        for (int32 I = 0; I < SampleCount; ++I)
        {
            float Sample = 0.0f;
            FMemory::Memcpy(&Sample, Src + I * 4, sizeof(float));
            const float Clamped = FMath::Clamp(Sample, -1.0f, 1.0f);
            Dst[I] = static_cast<int16>(FMath::RoundToInt(Clamped * 32767.0f));
        }
    }
    else
    {
        OutError = FString::Printf(
            TEXT("不支持的 WAV 编码格式（Format=%u, Bits=%u），仅支持 8/16/24 位 PCM 与 32 位浮点 WAV / Unsupported WAV encoding (Format=%u, Bits=%u)."),
            AudioFormat, BitsPerSample, AudioFormat, BitsPerSample);
        return nullptr;
    }

    if (PCM16Bytes.Num() == 0)
    {
        OutError = TEXT("WAV 音频数据为空 / WAV audio data is empty.");
        return nullptr;
    }

    USoundWaveProcedural* SoundWave = NewObject<USoundWaveProcedural>(GetTransientPackage());
    if (!SoundWave)
    {
        OutError = TEXT("创建 SoundWave 对象失败 / Failed to create SoundWave object.");
        return nullptr;
    }

    const int32 TotalSamplesPerChannel = (PCM16Bytes.Num() / 2) / NumChannels;
    OutDuration = static_cast<float>(TotalSamplesPerChannel) / static_cast<float>(SampleRate);

    SoundWave->SetSampleRate(static_cast<uint32>(SampleRate));
    SoundWave->NumChannels = NumChannels;
    SoundWave->Duration = OutDuration;
    SoundWave->SoundGroup = SOUNDGROUP_Default;
    SoundWave->bLooping = false;
    SoundWave->bProcedural = true;
    SoundWave->QueueAudio(PCM16Bytes.GetData(), PCM16Bytes.Num());

    return SoundWave;
}


/*-----------------------------------------------------------
    ULoadTextureFromFileAsyncAction
-----------------------------------------------------------*/

ULoadTextureFromFileAsyncAction* ULoadTextureFromFileAsyncAction::LoadTextureFromFileAsync(UObject* WorldContextObject, const FString& FilePath)
{
    ULoadTextureFromFileAsyncAction* Action = NewObject<ULoadTextureFromFileAsyncAction>();
    Action->CachedWorldContext = WorldContextObject;
    Action->TargetFilePath = FilePath;
    return Action;
}

void ULoadTextureFromFileAsyncAction::Activate()
{
    if (CachedWorldContext.IsValid())
    {
        RegisterWithGameInstance(CachedWorldContext.Get());
    }

    if (TargetFilePath.TrimStartAndEnd().IsEmpty())
    {
        OnFailed.Broadcast(TEXT("图片路径为空 / Image file path is empty."));
        OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(TEXT("图片路径为空 / Image file path is empty.")));
        SetReadyToDestroy();
        return;
    }

    const FString FullPath = GetAbsolutePath(TargetFilePath);
    if (!FPaths::FileExists(FullPath))
    {
        const FString Error = FString::Printf(TEXT("图片文件不存在: %s / Image file not found: %s"), *FullPath, *FullPath);
        OnFailed.Broadcast(Error);
        OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
        SetReadyToDestroy();
        return;
    }

    // 在游戏线程获取 ImageWrapper 模块，避免在后台线程调用 ModuleManager
    IImageWrapperModule* ImageModulePtr = &FModuleManager::LoadModuleChecked<IImageWrapperModule>("ImageWrapper");
    TWeakObjectPtr<ULoadTextureFromFileAsyncAction> WeakSelf(this);

    Async(EAsyncExecution::ThreadPool, [WeakSelf, FullPath, ImageModulePtr]()
    {
        TArray<uint8> FileData;
        if (!FFileHelper::LoadFileToArray(FileData, *FullPath))
        {
            AsyncTask(ENamedThreads::GameThread, [WeakSelf, FullPath]()
            {
                if (ULoadTextureFromFileAsyncAction* Self = WeakSelf.Get())
                {
                    const FString Error = FString::Printf(TEXT("读取图片文件失败: %s / Failed to read image file: %s"), *FullPath, *FullPath);
                    Self->OnFailed.Broadcast(Error);
                    Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
                    Self->SetReadyToDestroy();
                }
            });
            return;
        }

        int32 Width = 0;
        int32 Height = 0;
        TArray64<uint8> RawBGRA;
        const bool bDecoded = ImageModulePtr && SuperToolFileInternal::DecodeImageBytesToBGRA(*ImageModulePtr, FileData, Width, Height, RawBGRA);

        AsyncTask(ENamedThreads::GameThread, [WeakSelf, FullPath, bDecoded, Width, Height, MovedBGRA = MoveTemp(RawBGRA)]()
        {
            ULoadTextureFromFileAsyncAction* Self = WeakSelf.Get();
            if (!Self)
            {
                return;
            }

            if (!bDecoded)
            {
                const FString Error = FString::Printf(TEXT("解码图片失败: %s / Failed to decode image: %s"), *FullPath, *FullPath);
                Self->OnFailed.Broadcast(Error);
                Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
                Self->SetReadyToDestroy();
                return;
            }

            UTexture2D* Texture = SuperToolFileInternal::CreateTransientTextureFromBGRA(Width, Height, MovedBGRA.GetData(), MovedBGRA.Num());
            if (!Texture)
            {
                const FString Error = FString::Printf(TEXT("创建 Texture2D 失败: %s / Failed to create Texture2D: %s"), *FullPath, *FullPath);
                Self->OnFailed.Broadcast(Error);
                Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
                Self->SetReadyToDestroy();
                return;
            }

            Self->OnSuccess.Broadcast(Texture, Width, Height);
            Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Success());
            Self->SetReadyToDestroy();
        });
    });
}
