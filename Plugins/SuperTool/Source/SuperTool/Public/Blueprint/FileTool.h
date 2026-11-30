#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Engine/Texture2D.h"
#include "Shared/SuperToolResult.h"
#include "FileTool.generated.h"

class UTextureRenderTarget2D;
class USoundWave;

/** Fired when async texture loading succeeds. 异步加载外部图片成功时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FLoadTextureAsyncSuccessSignature, UTexture2D*, Texture, int32, Width, int32, Height);

/** Fired when async texture loading fails. 异步加载外部图片失败时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLoadTextureAsyncFailedSignature, const FString&, ErrorMessage);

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
/**
 * Runtime external file, image, texture, and audio utility library.
 * 运行时外部文件、图片、纹理与音频工具库。
 * 继承关系：UFileTool -> UBlueprintFunctionLibrary。
 * Inheritance: UFileTool -> UBlueprintFunctionLibrary.
 */
UCLASS(meta = (DisplayName = "SuperTool File Tool"))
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

    /**
     * Save a TextureRenderTarget2D to a PNG or JPEG file on disk (auto-detects format from file extension; defaults to PNG).
     * 将 TextureRenderTarget2D 保存为本地 PNG 或 JPG 图片文件（按扩展名自动判断格式，默认 PNG）。
     *
     * @param RenderTarget Source render target. 源 RenderTarget。
     * @param FilePath Output path (relative to ProjectDir or absolute). 输出文件路径（支持相对或绝对路径）。
     * @param bForceOpaqueAlpha Force alpha channel to 255 (recommended for SceneCapture2D). 是否强制 Alpha 通道不透明（SceneCapture2D 建议开启）。
     * @param Quality JPEG compression quality (1-100, ignored for PNG). JPG 压缩质量（1-100，PNG 格式忽略此项）。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Save RenderTarget To Image"))
    static bool SaveRenderTargetToImage(UTextureRenderTarget2D* RenderTarget, const FString& FilePath, bool bForceOpaqueAlpha = true, int32 Quality = 90);

    /**
     * Open a native Windows file selection dialog (works in both Editor and packaged Win64 builds).
     * 打开系统原生“打开文件”对话框（编辑器与 Win64 打包后均可使用）。
     *
     * @param DialogTitle Dialog window title. 对话框标题。
     * @param DefaultPath Initial directory (optional, relative or absolute). 初始目录（可选，支持相对或绝对路径）。
     * @param FileTypes Filter in "Label|*.ext;*.ext2|All Files|*.*" format. 文件过滤器，格式如 "Images (*.png;*.jpg)|*.png;*.jpg|All Files|*.*"。
     * @param bAllowMultiple Allow selecting multiple files. 是否允许多选。
     * @param OutFilePaths Selected file path(s). 选中的文件路径数组。
     * @return True if the user confirmed a selection. 用户确认选择返回 true，取消返回 false。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Open File Dialog"))
    static bool OpenFileDialog(
        const FString& DialogTitle,
        const FString& DefaultPath,
        const FString& FileTypes,
        bool bAllowMultiple,
        TArray<FString>& OutFilePaths
    );

    /**
     * Open a native Windows "Save File" dialog (works in both Editor and packaged Win64 builds).
     * 打开系统原生“保存文件”对话框（编辑器与 Win64 打包后均可使用）。
     *
     * @param DialogTitle Dialog window title. 对话框标题。
     * @param DefaultPath Initial directory (optional). 初始目录（可选）。
     * @param DefaultFileName Suggested file name (optional). 默认文件名（可选）。
     * @param FileTypes Filter in "Label|*.ext|All Files|*.*" format. 文件过滤器。
     * @param OutFilePath Selected destination file path. 选中的保存路径。
     * @return True if the user confirmed a path. 用户确认返回 true，取消返回 false。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Save File Dialog"))
    static bool SaveFileDialog(
        const FString& DialogTitle,
        const FString& DefaultPath,
        const FString& DefaultFileName,
        const FString& FileTypes,
        FString& OutFilePath
    );

    /**
     * Open a native Windows folder selection dialog (works in both Editor and packaged Win64 builds).
     * 打开系统原生“选择文件夹”对话框（编辑器与 Win64 打包后均可使用）。
     *
     * @param DialogTitle Dialog window title. 对话框标题。
     * @param DefaultPath Initial directory (optional). 初始目录（可选）。
     * @param OutFolderPath Selected folder path. 选中的文件夹路径。
     * @return True if the user confirmed a folder. 用户确认返回 true，取消返回 false。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Open Folder Dialog"))
    static bool OpenFolderDialog(
        const FString& DialogTitle,
        const FString& DefaultPath,
        FString& OutFolderPath
    );

    /**
     * Copy a file from SourcePath to DestPath (auto-creates destination parent directories).
     * 复制文件到目标路径（自动创建目标父目录，支持相对或绝对路径）。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Copy File"))
    static bool CopyExternalFile(const FString& SourcePath, const FString& DestPath, bool bOverwrite = true);

    /**
     * Move or rename a file from SourcePath to DestPath (auto-creates destination parent directories).
     * 移动或重命名文件（自动创建目标父目录，支持相对或绝对路径）。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Move File"))
    static bool MoveExternalFile(const FString& SourcePath, const FString& DestPath, bool bOverwrite = true);

    /**
     * Delete a file at the given relative or absolute path.
     * 删除指定路径的文件。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Delete File"))
    static bool DeleteExternalFile(const FString& FilePath);

    /**
     * Create a directory (and any missing parent directories).
     * 创建目录（自动递归创建父目录）。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Create Directory"))
    static bool CreateFolder(const FString& FolderPath);

    /**
     * Delete a directory (optionally recursively deleting all contents).
     * 删除目录（可选递归删除目录内所有内容）。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Delete Directory"))
    static bool DeleteFolder(const FString& FolderPath, bool bRecursive = true);

    /**
     * Check whether a directory exists at the given relative or absolute path.
     * 检查指定目录是否存在。
     */
    UFUNCTION(BlueprintPure, Category = "SuperTool|File", meta = (DisplayName = "Does Directory Exist"))
    static bool DoesFolderExist(const FString& FolderPath);

    /**
     * Get the size of a file in bytes, or -1 if the file does not exist.
     * 获取文件大小（字节），文件不存在时返回 -1。
     */
    UFUNCTION(BlueprintPure, Category = "SuperTool|File", meta = (DisplayName = "Get File Size"))
    static int64 GetExternalFileSize(const FString& FilePath);

    /**
     * Get the last modified UTC timestamp of a file.
     * 获取文件最后修改时间（UTC）。
     */
    UFUNCTION(BlueprintPure, Category = "SuperTool|File", meta = (DisplayName = "Get File Modified Time"))
    static FDateTime GetExternalFileModifiedTime(const FString& FilePath, bool& bFound);

    /**
     * Read raw binary bytes from a file on disk.
     * 从磁盘文件读取原始二进制字节数组。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Read File Bytes"))
    static bool ReadFileBytes(const FString& FilePath, TArray<uint8>& OutBytes);

    /**
     * Write raw binary bytes to a file on disk (auto-creates parent directories).
     * 将原始二进制字节数组写入磁盘文件（自动创建父目录）。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Write File Bytes"))
    static bool WriteFileBytes(const FString& FilePath, const TArray<uint8>& Bytes);

    /**
     * Load an external WAV file (PCM 8/16/24-bit or IEEE Float 32-bit) from disk as a playable SoundWave at runtime.
     * The returned SoundWave can be passed directly to Play Sound 2D / Spawn Sound 2D (streams once; call again to replay).
     * 运行时从磁盘加载外部 WAV 音频（支持 8/16/24 位 PCM 与 32 位浮点 WAV）为可播放的 SoundWave，无需重新打包。
     * 返回的 SoundWave 可直接传给 Play Sound 2D / Spawn Sound 2D（流式播放一次，重复播放请重新调用）。
     *
     * @param FilePath Relative path (from ProjectDir) or absolute file path. 相对路径（基于项目目录）或绝对路径。
     * @param OutDuration Duration of the loaded audio in seconds. 加载成功的音频时长（秒）。
     * @param OutError Error message if loading or parsing failed. 失败时的错误原因。
     * @return Playable SoundWave, or nullptr on failure. 成功返回 SoundWave，失败返回 nullptr。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (DisplayName = "Load WAV From File"))
    static USoundWave* LoadWavFromFile(const FString& FilePath, float& OutDuration, FString& OutError);
};

/**
 * Async Blueprint node that reads and decodes an external image file on a background thread without blocking the game thread.
 * 异步外部图片加载蓝图节点：在后台线程完成读盘与解码，再于游戏线程创建 Texture2D，避免加载大图时卡顿。
 * 继承关系：ULoadTextureFromFileAsyncAction -> UBlueprintAsyncActionBase。
 * Inheritance: ULoadTextureFromFileAsyncAction -> UBlueprintAsyncActionBase.
 */
UCLASS(meta = (DisplayName = "Load Texture From File Async"))
class SUPERTOOL_API ULoadTextureFromFileAsyncAction : public UBlueprintAsyncActionBase
{
    GENERATED_BODY()

public:
    /** Unified terminal result. Existing OnSuccess/OnFailed events remain available for compatibility. */
    UPROPERTY(BlueprintAssignable, Category = "SuperTool|File")
    FSuperToolAsyncCompletedSignature OnCompleted;

    /** Fired on the game thread when the Texture2D is ready. 图片解码并创建 Texture2D 成功时触发。 */
    UPROPERTY(BlueprintAssignable, Category = "SuperTool|File")
    FLoadTextureAsyncSuccessSignature OnSuccess;

    /** Fired on the game thread if reading or decoding fails. 读取或解码失败时触发。 */
    UPROPERTY(BlueprintAssignable, Category = "SuperTool|File")
    FLoadTextureAsyncFailedSignature OnFailed;

    /**
     * Asynchronously load an external image (PNG/JPG/JPEG/BMP/TGA) from disk as a Texture2D.
     * 异步从磁盘加载外部图片（支持相对路径与绝对路径）为 Texture2D，不阻塞游戏线程。
     *
     * @param WorldContextObject World context. 世界上下文（蓝图自动传入）。
     * @param FilePath Relative path (from ProjectDir) or absolute file path. 相对路径（基于项目目录）或绝对路径。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|File", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Load Texture From File Async"))
    static ULoadTextureFromFileAsyncAction* LoadTextureFromFileAsync(UObject* WorldContextObject, const FString& FilePath);

    virtual void Activate() override;

private:
    FString TargetFilePath;
    TWeakObjectPtr<UObject> CachedWorldContext;
};
