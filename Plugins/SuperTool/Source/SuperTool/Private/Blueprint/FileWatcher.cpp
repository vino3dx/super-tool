#include "FileWatcher.h"
#include "Core/SuperToolPath.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Async/Async.h"
#include "Async/AsyncWork.h"

namespace
{
	FString ResolveWatchFolderPath(const FString& InPath)
	{
		FString Trimmed = InPath.TrimStartAndEnd();
		if (Trimmed.IsEmpty())
		{
			return FString();
		}

		return SuperToolPath::ResolveRuntimeDirectory(Trimmed);
	}
}

AFileWatcher::AFileWatcher()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AFileWatcher::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopWatchingFolder();

	Super::EndPlay(EndPlayReason);
}

bool AFileWatcher::StartWatchingFolder(const FString& DirectoryPath, const FString& ExtensionFilter, bool bRecursive, float PollIntervalSeconds)
{
	StopWatchingFolder();
	LastError.Empty();

	const FString ResolvedFolder = ResolveWatchFolderPath(DirectoryPath);
	if (ResolvedFolder.IsEmpty())
	{
		ReportError(TEXT("监听目录路径为空 / Watch folder path is empty."));
		return false;
	}

	if (!IFileManager::Get().DirectoryExists(*ResolvedFolder))
	{
		ReportError(FString::Printf(TEXT("监听目录不存在：%s / Watch folder does not exist: %s"), *ResolvedFolder, *ResolvedFolder));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		ReportError(TEXT("World 不可用，无法启动目录监听 / World is not available; cannot start folder watching."));
		return false;
	}

	WatchedFolderAbs = ResolvedFolder;
	bWatchRecursive = bRecursive;
	ParseFilters(ExtensionFilter);

	// 建立初始快照，仅对启动之后发生的变更触发事件
	BuildSnapshot(KnownFiles);
	bIsWatching = true;
	++WatchSerial;

	const float ClampedInterval = FMath::Max(0.5f, PollIntervalSeconds);
	World->GetTimerManager().SetTimer(PollTimer, this, &AFileWatcher::PollChangesNow, ClampedInterval, true);
	return true;
}

void AFileWatcher::StopWatchingFolder()
{
	++WatchSerial;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PollTimer);
	}
	PollTimer.Invalidate();

	KnownFiles.Empty();
	AllowedExtensions.Empty();
	bIsWatching = false;
}

FString AFileWatcher::GetWatchedFolder() const
{
	return WatchedFolderAbs;
}

FString AFileWatcher::GetLastError() const
{
	return LastError;
}

void AFileWatcher::ParseFilters(const FString& FilterString)
{
	AllowedExtensions.Reset();

	FString Trimmed = FilterString.TrimStartAndEnd();
	if (Trimmed.IsEmpty() || Trimmed == TEXT("*") || Trimmed == TEXT("*.*"))
	{
		return;
	}

	// 支持分号、逗号或空格分隔的扩展名，如 "*.png;*.jpg" 或 ".json, .txt"
	Trimmed.ReplaceInline(TEXT(","), TEXT(";"));
	TArray<FString> Tokens;
	Trimmed.ParseIntoArray(Tokens, TEXT(";"), true);

	for (FString Token : Tokens)
	{
		Token.TrimStartAndEndInline();
		if (Token.IsEmpty() || Token == TEXT("*") || Token == TEXT("*.*"))
		{
			AllowedExtensions.Reset();
			return;
		}

		if (Token.StartsWith(TEXT("*.")))
		{
			Token = Token.Mid(1); // 保留前导 '.'
		}
		else if (!Token.StartsWith(TEXT(".")))
		{
			Token = TEXT(".") + Token;
		}

		AllowedExtensions.AddUnique(Token.ToLower());
	}
}

bool AFileWatcher::MatchesFilter(const FString& FilePath) const
{
	if (AllowedExtensions.Num() == 0)
	{
		return true;
	}

	const FString Ext = FPaths::GetExtension(FilePath, true).ToLower();
	return AllowedExtensions.Contains(Ext);
}

void AFileWatcher::BuildSnapshot(TMap<FString, FFileStamp>& OutSnapshot) const
{
	OutSnapshot.Reset();

	IFileManager& FileManager = IFileManager::Get();
	auto Visitor = [this, &FileManager, &OutSnapshot](const TCHAR* FilenameOrDirectory, bool bIsDirectory) -> bool
	{
		if (bIsDirectory)
		{
			return true;
		}

		FString FullPath(FilenameOrDirectory);
		FPaths::NormalizeFilename(FullPath);
		if (!MatchesFilter(FullPath))
		{
			return true;
		}

		const FFileStatData Stat = FileManager.GetStatData(FilenameOrDirectory);
		if (Stat.bIsValid && !Stat.bIsDirectory)
		{
			FFileStamp Stamp;
			Stamp.Size = Stat.FileSize;
			Stamp.ModifiedTime = Stat.ModificationTime;
			OutSnapshot.Add(MoveTemp(FullPath), Stamp);
		}
		return true;
	};

	if (bWatchRecursive)
	{
		FileManager.IterateDirectoryRecursively(*WatchedFolderAbs, Visitor);
	}
	else
	{
		FileManager.IterateDirectory(*WatchedFolderAbs, Visitor);
	}
}

void AFileWatcher::PollChangesNow()
{
	if (!bIsWatching || WatchedFolderAbs.IsEmpty() || bScanInFlight)
	{
		return;
	}

	if (!IFileManager::Get().DirectoryExists(*WatchedFolderAbs))
	{
		StopWatchingFolder();
		ReportError(FString::Printf(TEXT("被监听目录已不存在，监听已停止：%s / Watched folder no longer exists; watching stopped: %s"), *WatchedFolderAbs, *WatchedFolderAbs));
		return;
	}

	bScanInFlight = true;
	const uint32 ScanSerial = WatchSerial;
	const FString Folder = WatchedFolderAbs;
	const bool bRecursive = bWatchRecursive;
	const TArray<FString> Extensions = AllowedExtensions;
	TWeakObjectPtr<AFileWatcher> WeakThis(this);
	Async(EAsyncExecution::ThreadPool, [WeakThis, ScanSerial, Folder, bRecursive, Extensions]()
	{
		TMap<FString, FFileStamp> Snapshot;
		IFileManager& FileManager = IFileManager::Get();
		auto Visitor = [&FileManager, &Snapshot, &Extensions](const TCHAR* Path, bool bIsDirectory)
		{
			if (bIsDirectory || Snapshot.Num() >= 100000) { return Snapshot.Num() < 100000; }
			FString Normalized(Path);
			FPaths::NormalizeFilename(Normalized);
			if (Extensions.Num() > 0 && !Extensions.Contains(FPaths::GetExtension(Normalized, true).ToLower())) { return true; }
			const FFileStatData Stat = FileManager.GetStatData(Path);
			if (Stat.bIsValid && !Stat.bIsDirectory) { FFileStamp Stamp; Stamp.Size = Stat.FileSize; Stamp.ModifiedTime = Stat.ModificationTime; Snapshot.Add(MoveTemp(Normalized), Stamp); }
			return Snapshot.Num() < 100000;
		};
		if (bRecursive) { FileManager.IterateDirectoryRecursively(*Folder, Visitor); }
		else { FileManager.IterateDirectory(*Folder, Visitor); }
		AsyncTask(ENamedThreads::GameThread, [WeakThis, ScanSerial, Snapshot = MoveTemp(Snapshot)]() mutable
		{
			if (AFileWatcher* Self = WeakThis.Get()) { Self->CompleteSnapshot(ScanSerial, MoveTemp(Snapshot)); }
		});
	});
	return;
}

void AFileWatcher::CompleteSnapshot(uint32 ScanSerial, TMap<FString, FFileStamp>&& CurrentSnapshot)
{
	bScanInFlight = false;
	if (!bIsWatching || ScanSerial != WatchSerial) { return; }

	TArray<FString> CreatedFiles;
	TArray<FString> ModifiedFiles;
	TArray<FString> DeletedFiles;

	for (const TPair<FString, FFileStamp>& Pair : CurrentSnapshot)
	{
		const FFileStamp* OldStamp = KnownFiles.Find(Pair.Key);
		if (!OldStamp)
		{
			CreatedFiles.Add(Pair.Key);
		}
		else if (OldStamp->Size != Pair.Value.Size || OldStamp->ModifiedTime != Pair.Value.ModifiedTime)
		{
			ModifiedFiles.Add(Pair.Key);
		}
	}

	for (const TPair<FString, FFileStamp>& Pair : KnownFiles)
	{
		if (!CurrentSnapshot.Contains(Pair.Key))
		{
			DeletedFiles.Add(Pair.Key);
		}
	}

	KnownFiles = MoveTemp(CurrentSnapshot);

	// 按路径排序，保证事件顺序稳定
	CreatedFiles.Sort();
	ModifiedFiles.Sort();
	DeletedFiles.Sort();

	const uint32 Serial = WatchSerial;

	for (const FString& Path : CreatedFiles)
	{
		OnFileCreated.Broadcast(Path);
		if (Serial != WatchSerial) { return; }
		OnFileChanged.Broadcast(Path, EFileWatchChangeType::Created);
		if (Serial != WatchSerial) { return; }
	}

	for (const FString& Path : ModifiedFiles)
	{
		OnFileModified.Broadcast(Path);
		if (Serial != WatchSerial) { return; }
		OnFileChanged.Broadcast(Path, EFileWatchChangeType::Modified);
		if (Serial != WatchSerial) { return; }
	}

	for (const FString& Path : DeletedFiles)
	{
		OnFileDeleted.Broadcast(Path);
		if (Serial != WatchSerial) { return; }
		OnFileChanged.Broadcast(Path, EFileWatchChangeType::Deleted);
		if (Serial != WatchSerial) { return; }
	}
}

void AFileWatcher::ReportError(const FString& InError)
{
	LastError = InError;
	OnWatchError.Broadcast(InError);
}
