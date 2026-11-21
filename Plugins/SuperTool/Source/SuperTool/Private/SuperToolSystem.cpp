#include "SuperToolSystem.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/FileManager.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogSuperToolSystem, Log, All);

void USystemTool::CopyTextToClipboard(const FString& Text)
{
	FPlatformApplicationMisc::ClipboardCopy(*Text);
}

FString USystemTool::PasteTextFromClipboard()
{
	FString Result;
	FPlatformApplicationMisc::ClipboardPaste(Result);
	return Result;
}

bool USystemTool::LaunchExternalProcess(const FString& ExecutablePath, const FString& Arguments, bool bHidden, int32& OutProcessId)
{
	OutProcessId = 0;

	const FString TrimmedExe = ExecutablePath.TrimStartAndEnd();
	if (TrimmedExe.IsEmpty())
	{
		return false;
	}

	uint32 ProcessId = 0;
	FProcHandle Handle = FPlatformProcess::CreateProc(
		*TrimmedExe,
		*Arguments,
		true,     // bLaunchDetached
		bHidden,  // bLaunchHidden
		bHidden,  // bLaunchReallyHidden
		&ProcessId,
		0,
		nullptr,
		nullptr
	);

	if (!Handle.IsValid())
	{
		UE_LOG(LogSuperToolSystem, Warning, TEXT("启动外部进程失败: %s / Failed to launch process: %s"), *TrimmedExe, *TrimmedExe);
		return false;
	}

	OutProcessId = static_cast<int32>(ProcessId);
	FPlatformProcess::CloseProc(Handle);
	return true;
}

bool USystemTool::OpenURLInBrowser(const FString& URL)
{
	const FString Trimmed = URL.TrimStartAndEnd();
	if (!Trimmed.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase)
		&& !Trimmed.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase))
	{
		UE_LOG(LogSuperToolSystem, Warning, TEXT("非法网页 URL（仅允许 http:// 或 https://）: %s"), *Trimmed);
		return false;
	}

	FString Error;
	FPlatformProcess::LaunchURL(*Trimmed, nullptr, &Error);
	if (!Error.IsEmpty())
	{
		UE_LOG(LogSuperToolSystem, Warning, TEXT("打开浏览器失败: %s"), *Error);
		return false;
	}
	return true;
}

bool USystemTool::OpenFolderInExplorer(const FString& FolderPath)
{
	FString Path = FolderPath.TrimStartAndEnd();
	if (Path.IsEmpty())
	{
		Path = GetProjectOrLaunchDirectory();
	}
	else if (FPaths::IsRelative(Path))
	{
		Path = FPaths::Combine(GetProjectOrLaunchDirectory(), Path);
	}

	FPaths::NormalizeDirectoryName(Path);
	if (!IFileManager::Get().DirectoryExists(*Path))
	{
		UE_LOG(LogSuperToolSystem, Warning, TEXT("目录不存在: %s / Directory does not exist: %s"), *Path, *Path);
		return false;
	}

	FPlatformProcess::ExploreFolder(*Path);
	return true;
}

FString USystemTool::GetCommandLineArgumentValue(const FString& Key, const FString& DefaultValue, bool& bFound)
{
	bFound = false;
	FString CleanKey = Key.TrimStartAndEnd();
	while (CleanKey.StartsWith(TEXT("-")))
	{
		CleanKey.RightChopInline(1);
	}
	if (CleanKey.EndsWith(TEXT("=")))
	{
		CleanKey.LeftChopInline(1);
	}
	if (CleanKey.IsEmpty())
	{
		return DefaultValue;
	}

	const FString MatchToken = FString::Printf(TEXT("-%s="), *CleanKey);
	FString Value;
	if (FParse::Value(FCommandLine::Get(), *MatchToken, Value))
	{
		bFound = true;
		return Value;
	}

	return DefaultValue;
}

bool USystemTool::HasCommandLineFlag(const FString& Flag)
{
	FString CleanFlag = Flag.TrimStartAndEnd();
	while (CleanFlag.StartsWith(TEXT("-")))
	{
		CleanFlag.RightChopInline(1);
	}
	if (CleanFlag.IsEmpty())
	{
		return false;
	}

	return FParse::Param(FCommandLine::Get(), *CleanFlag);
}

FString USystemTool::GetSystemEnvironmentVariable(const FString& VariableName)
{
	const FString Trimmed = VariableName.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return FString();
	}

	return FPlatformMisc::GetEnvironmentVariable(*Trimmed);
}

int64 USystemTool::GetUnixTimestampSeconds()
{
	return FDateTime::UtcNow().ToUnixTimestamp();
}

int64 USystemTool::GetUnixTimestampMilliseconds()
{
	const FDateTime Now = FDateTime::UtcNow();
	const int64 Seconds = Now.ToUnixTimestamp();
	return Seconds * 1000LL + static_cast<int64>(Now.GetMillisecond());
}

FString USystemTool::GetFormattedLocalTime(const FString& Format)
{
	const FString EffectiveFormat = Format.IsEmpty() ? TEXT("%Y-%m-%d %H:%M:%S") : Format;
	return FDateTime::Now().ToString(*EffectiveFormat);
}

FString USystemTool::GetMachineName()
{
	return FPlatformProcess::ComputerName();
}

FString USystemTool::GetProjectOrLaunchDirectory()
{
#if WITH_EDITOR
	FString Dir = FPaths::ProjectDir();
#else
	FString Dir = FPaths::LaunchDir();
#endif
	FPaths::NormalizeDirectoryName(Dir);
	return Dir;
}

FString USystemTool::Base64Encode(const FString& PlainText)
{
	FTCHARToUTF8 Utf8(*PlainText);
	return FBase64::Encode(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}

FString USystemTool::Base64Decode(const FString& Base64Text, bool& bSuccess)
{
	bSuccess = false;
	const FString Trimmed = Base64Text.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		bSuccess = true;
		return FString();
	}

	TArray<uint8> Bytes;
	if (!FBase64::Decode(Trimmed, Bytes))
	{
		return FString();
	}

	bSuccess = true;
	if (Bytes.Num() == 0)
	{
		return FString();
	}

	FUTF8ToTCHAR Convert(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
	return FString(Convert.Length(), Convert.Get());
}
