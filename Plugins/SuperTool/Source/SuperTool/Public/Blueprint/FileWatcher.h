#pragma once

#include "CoreMinimal.h"
#include "SuperToolActor.h"
#include "FileWatcher.generated.h"

/**
 * Type of detected file system change.
 * 检测到的文件变更类型。
 */
UENUM(BlueprintType)
enum class EFileWatchChangeType : uint8
{
	/** A new matching file appeared. / 新增了匹配的文件。 */
	Created  UMETA(DisplayName = "Created", ToolTip = "A new matching file appeared. / 新增了匹配的文件。"),
	/** An existing file's size or modified timestamp changed. / 已有文件的大小或修改时间发生变化。 */
	Modified UMETA(DisplayName = "Modified", ToolTip = "An existing file's size or modified timestamp changed. / 已有文件的大小或修改时间发生变化。"),
	/** A previously tracked file was removed. / 已跟踪的文件被删除或移走。 */
	Deleted  UMETA(DisplayName = "Deleted", ToolTip = "A previously tracked file was removed. / 已跟踪的文件被删除或移走。")
};

/** Fired for any file change (Created / Modified / Deleted). 任意文件变更（新增/修改/删除）时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFileWatchChangedSignature, const FString&, FilePath, EFileWatchChangeType, ChangeType);

/** Fired when a specific file event occurs. 单个文件事件（新增、修改或删除）发生时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFileWatchSingleSignature, const FString&, FilePath);

/** Fired when a FileWatcher error occurs. 目录监听发生错误时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFileWatchErrorSignature, const FString&, ErrorMessage);

/**
 * Lightweight directory watcher actor for runtime hot-reloading of external images, configs, and data files.
 * Uses non-blocking timer snapshots without locking the watched folder or spawning extra threads.
 * 轻量级外部目录监听 Actor，适用于展厅图片、配置与数据文件的运行时热更新。
 * 采用非阻塞定时快照对比，不锁定被监听文件夹、不创建额外线程，Actor 结束时自动停止。
 * 继承关系：AFileWatcher -> ASuperToolActor -> AActor。
 * Inheritance: AFileWatcher -> ASuperToolActor -> AActor.
 */
UCLASS(Blueprintable, meta = (DisplayName = "SuperTool File Watcher"))
class SUPERTOOL_API AFileWatcher : public ASuperToolActor
{
	GENERATED_BODY()

public:
	AFileWatcher();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	/**
	 * Whether directory watching is currently active.
	 * 当前是否正在监听目录。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "SuperTool|FileWatcher")
	bool bIsWatching = false;

	/**
	 * Start watching a directory for file creations, modifications, and deletions.
	 * 开始监听指定目录中的文件新增、修改与删除；重复调用会先停止旧监听。
	 *
	 * @param DirectoryPath Absolute path or path relative to ProjectDir (Editor) / LaunchDir (Packaged). 目录路径（支持绝对路径或相对路径）。
	 * @param ExtensionFilter Optional semicolon/comma-separated filters such as "*.png;*.jpg;*.json" (empty or "*" watches all files). 扩展名过滤器，如 "*.png;*.jpg;*.json"（留空或 "*" 监听所有文件）。
	 * @param bRecursive Watch subdirectories recursively. 是否递归监听子目录。
	 * @param PollIntervalSeconds Snapshot check interval in seconds (minimum 0.5s, default 10s). 检查间隔（秒，最小 0.5 秒，默认 10 秒）。
	 * @return True if the folder exists and watching started. 目录存在且成功启动监听返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|FileWatcher", meta = (DisplayName = "Start Watching Folder"))
	bool StartWatchingFolder(
		UPARAM(DisplayName = "Folder Path") const FString& DirectoryPath,
		const FString& ExtensionFilter = TEXT("*"),
		bool bRecursive = false,
		float PollIntervalSeconds = 10.0f
	);

	/**
	 * Stop watching and release snapshot memory.
	 * 停止监听并释放快照缓存。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|FileWatcher", meta = (DisplayName = "Stop Watching Folder"))
	void StopWatchingFolder();

	/**
	 * Trigger an immediate scan outside the regular timer interval.
	 * 立即执行一次目录扫描（无需等待下一次定时周期）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|FileWatcher", meta = (DisplayName = "Poll File Changes Now"))
	void PollChangesNow();

	/**
	 * Get the resolved absolute path of the currently watched folder.
	 * 获取当前正在监听目录的完整绝对路径。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|FileWatcher", meta = (DisplayName = "Get Watched Folder"))
	FString GetWatchedFolder() const;

	/**
	 * Get the last error message; cleared after a successful start.
	 * 获取最近一次错误信息。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|FileWatcher", meta = (DisplayName = "Get Last File Watcher Error"))
	FString GetLastError() const;

	/** Fired on any Created / Modified / Deleted change. 任意新增、修改或删除事件均会触发。 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|FileWatcher")
	FFileWatchChangedSignature OnFileChanged;

	/** Fired when a new matching file is detected. 检测到新文件时触发。 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|FileWatcher")
	FFileWatchSingleSignature OnFileCreated;

	/** Fired when an existing matching file is modified. 检测到文件修改时触发。 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|FileWatcher")
	FFileWatchSingleSignature OnFileModified;

	/** Fired when a tracked file is deleted or moved away. 检测到文件被删除或移走时触发。 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|FileWatcher")
	FFileWatchSingleSignature OnFileDeleted;

	/** Fired when an error occurs (e.g. invalid or missing folder). 发生错误（如目录不存在）时触发。 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|FileWatcher")
	FFileWatchErrorSignature OnWatchError;

private:
	struct FFileStamp
	{
		int64 Size = 0;
		FDateTime ModifiedTime;
	};

	void BuildSnapshot(TMap<FString, FFileStamp>& OutSnapshot) const;
	void CompleteSnapshot(uint32 ScanSerial, TMap<FString, FFileStamp>&& CurrentSnapshot);
	bool MatchesFilter(const FString& FilePath) const;
	void ParseFilters(const FString& FilterString);
	void ReportError(const FString& InError);

	FTimerHandle PollTimer;
	uint32 WatchSerial = 0;
	bool bScanInFlight = false;

	FString WatchedFolderAbs;
	bool bWatchRecursive = false;
	TArray<FString> AllowedExtensions; // Lowercase extensions with leading dot (e.g. ".png"), empty means all files.
	TMap<FString, FFileStamp> KnownFiles;
	FString LastError;
};
