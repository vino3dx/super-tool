#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Engine/Texture2D.h"
#include "FileTool.generated.h"

/**
 * 图片 + 文本 数据结构
 */
USTRUCT(BlueprintType)
struct SUPERTOOL_API FDataStructure
{
    GENERATED_BODY()

public:

    FDataStructure()
        : Title(TEXT(""))
        , Content(TEXT(""))
        , Image(nullptr)
    {
    }

    /** 标题（通常为文件名） */
    UPROPERTY(BlueprintReadWrite, Category = "SuperTool|File")
    FString Title = TEXT("");

    /** 文本内容 */
    UPROPERTY(BlueprintReadWrite, Category = "SuperTool|File")
    FString Content = TEXT("");

    /** 关联图片 */
    UPROPERTY(BlueprintReadWrite, Category = "SuperTool|File")
    TObjectPtr<UTexture2D> Image = nullptr;
};


/**
 * 文件读取工具库
 */
UCLASS()
class SUPERTOOL_API UFileTool : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:

    /** 读取TXT文件 */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File")
    static FString ReadText(const FString& Path);

    /**
     * Write UTF-8 text to a file (creates parent directories automatically). Supports relative or absolute paths.
     * 写入 UTF-8 文本到文件（自动创建父目录），支持相对路径或绝对路径。
     *
     * @param Path Relative path (from ProjectDir) or absolute file path. 相对路径（基于项目目录）或绝对路径。
     * @param Content Text content to write. 要写入的文本内容。
     * @param bAppend True to append to existing file; false to overwrite. 为 true 追加写入，false 覆盖写入。
     * @return True when the file was written successfully. 写入成功返回 true。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Write Text"))
    static bool WriteText(const FString& Path, const FString& Content, bool bAppend = false);

    /**
     * Check whether a file exists at the given relative or absolute path.
     * 检查指定相对路径或绝对路径的文件是否存在。
     */
    UFUNCTION(BlueprintPure, Category = "SuperTool|File", meta = (DisplayName = "Does File Exist"))
    static bool DoesFileExist(const FString& Path);

    /**
     * List files in a folder sorted alphabetically. Supports relative or absolute paths.
     * 列出目录中的文件并按字母顺序排序，支持相对路径或绝对路径。
     *
     * @param FolderPath Relative folder path (from ProjectDir) or absolute folder path. 相对或绝对目录路径。
     * @param ExtensionFilter Wildcard filter such as "*", "*.png", "*.txt". 通配符过滤器（如 "*"、"*.png"、"*.txt"）。
     * @param bRecursive Whether to search subdirectories recursively. 是否递归搜索子目录。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "List Files In Folder"))
    static TArray<FString> ListFilesInFolder(const FString& FolderPath, const FString& ExtensionFilter = TEXT("*"), bool bRecursive = true);

    /** 读取文件夹内所有TXT */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File")
    static TArray<FString> LoadAllExternalTexts(const FString& RelativeFolder);

    /** 从磁盘加载图片 */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File")
    static UTexture2D* LoadTextureFromFile(const FString& FilePath);

    /**
     * Save a Texture2D (BGRA8 transient/uncompressed texture) to a PNG file on disk.
     * 将 Texture2D（BGRA8 未压缩纹理）保存为本地 PNG 图片文件（自动创建父目录，支持相对与绝对路径）。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Save Texture To PNG"))
    static bool SaveTextureToPNG(UTexture2D* Texture, const FString& FilePath);

    /** 加载单张图片 */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File")
    static UTexture2D* LoadSingleExternalImageAsTexture(const FString& RelativeFilePath);

    /** 加载所有图片 */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File")
    static TArray<UTexture2D*> LoadAllExternalImages(const FString& RelativeFolder);

    /** 加载图片 + TXT */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File")
    static TArray<FDataStructure> LoadAllExternalImagesAndTexts(const FString& RelativeFolder);
};