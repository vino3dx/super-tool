#include "ConfigLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogSuperToolConfig, Log, All);

FString UConfigLibrary::GetConfigPath(const FString& FileName)
{
	FString Trimmed = FileName.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		Trimmed = TEXT("Config.ini");
	}

	FString FullPath;
	if (!FPaths::IsRelative(Trimmed))
	{
		FullPath = Trimmed;
	}
	else
	{
#if WITH_EDITOR
		// 编辑器模式：项目目录
		const FString BaseDir = FPaths::ProjectDir();
#else
		// 打包模式：exe目录
		const FString BaseDir = FPaths::LaunchDir();
#endif
		FullPath = FPaths::Combine(BaseDir, Trimmed);
	}

	FPaths::NormalizeFilename(FullPath);
	return FullPath;
}

FString UConfigLibrary::ReadConfig(const FString& FileName, const FString& Section, const FString& Key, const FString& DefaultValue)
{
	if (!GConfig || Section.IsEmpty() || Key.IsEmpty())
	{
		return DefaultValue;
	}

	const FString FullPath = GetConfigPath(FileName);
	if (!FPaths::FileExists(FullPath))
	{
		return DefaultValue;
	}

	GConfig->LoadFile(FullPath);

	FString Result;
	if (GConfig->GetString(*Section, *Key, Result, FullPath))
	{
		return Result;
	}

	return DefaultValue;
}

void UConfigLibrary::WriteConfig(const FString& FileName, const FString& Section, const FString& Key, const FString& Value)
{
	WriteConfigEx(FileName, Section, Key, Value);
}

bool UConfigLibrary::WriteConfigEx(const FString& FileName, const FString& Section, const FString& Key, const FString& Value)
{
	if (!GConfig || Section.IsEmpty() || Key.IsEmpty())
	{
		return false;
	}

	const FString FullPath = GetConfigPath(FileName);
	const FString Directory = FPaths::GetPath(FullPath);
	if (!Directory.IsEmpty() && !IFileManager::Get().DirectoryExists(*Directory))
	{
		if (!IFileManager::Get().MakeDirectory(*Directory, true))
		{
			UE_LOG(LogSuperToolConfig, Warning, TEXT("无法创建配置目录: %s / Failed to create config directory: %s"), *Directory, *Directory);
			return false;
		}
	}

	if (!FPaths::FileExists(FullPath))
	{
		if (!FFileHelper::SaveStringToFile(TEXT(""), *FullPath))
		{
			UE_LOG(LogSuperToolConfig, Warning, TEXT("无法创建配置文件: %s / Failed to create config file: %s"), *FullPath, *FullPath);
			return false;
		}
	}

	GConfig->LoadFile(FullPath);
	GConfig->SetString(*Section, *Key, *Value, FullPath);
	GConfig->Flush(false, FullPath);

	return FPaths::FileExists(FullPath);
}

int32 UConfigLibrary::ReadConfigInt(const FString& FileName, const FString& Section, const FString& Key, int32 DefaultValue)
{
	const FString Raw = ReadConfig(FileName, Section, Key, FString());
	if (Raw.IsEmpty())
	{
		return DefaultValue;
	}

	int32 Parsed = DefaultValue;
	if (LexTryParseString(Parsed, *Raw.TrimStartAndEnd()))
	{
		return Parsed;
	}
	return DefaultValue;
}

float UConfigLibrary::ReadConfigFloat(const FString& FileName, const FString& Section, const FString& Key, float DefaultValue)
{
	const FString Raw = ReadConfig(FileName, Section, Key, FString());
	if (Raw.IsEmpty())
	{
		return DefaultValue;
	}

	float Parsed = DefaultValue;
	if (LexTryParseString(Parsed, *Raw.TrimStartAndEnd()))
	{
		return Parsed;
	}
	return DefaultValue;
}

bool UConfigLibrary::ReadConfigBool(const FString& FileName, const FString& Section, const FString& Key, bool DefaultValue)
{
	const FString Raw = ReadConfig(FileName, Section, Key, FString()).TrimStartAndEnd();
	if (Raw.IsEmpty())
	{
		return DefaultValue;
	}

	if (Raw.Equals(TEXT("true"), ESearchCase::IgnoreCase) || Raw == TEXT("1") || Raw.Equals(TEXT("yes"), ESearchCase::IgnoreCase))
	{
		return true;
	}
	if (Raw.Equals(TEXT("false"), ESearchCase::IgnoreCase) || Raw == TEXT("0") || Raw.Equals(TEXT("no"), ESearchCase::IgnoreCase))
	{
		return false;
	}

	return DefaultValue;
}

bool UConfigLibrary::WriteConfigInt(const FString& FileName, const FString& Section, const FString& Key, int32 Value)
{
	return WriteConfigEx(FileName, Section, Key, FString::FromInt(Value));
}

bool UConfigLibrary::WriteConfigFloat(const FString& FileName, const FString& Section, const FString& Key, float Value)
{
	return WriteConfigEx(FileName, Section, Key, FString::SanitizeFloat(Value));
}

bool UConfigLibrary::WriteConfigBool(const FString& FileName, const FString& Section, const FString& Key, bool Value)
{
	return WriteConfigEx(FileName, Section, Key, Value ? TEXT("true") : TEXT("false"));
}

bool UConfigLibrary::HasConfigKey(const FString& FileName, const FString& Section, const FString& Key)
{
	if (!GConfig || Section.IsEmpty() || Key.IsEmpty())
	{
		return false;
	}

	const FString FullPath = GetConfigPath(FileName);
	if (!FPaths::FileExists(FullPath))
	{
		return false;
	}

	GConfig->LoadFile(FullPath);
	FString Dummy;
	return GConfig->GetString(*Section, *Key, Dummy, FullPath);
}

bool UConfigLibrary::RemoveConfigKey(const FString& FileName, const FString& Section, const FString& Key)
{
	if (!GConfig || Section.IsEmpty() || Key.IsEmpty())
	{
		return false;
	}

	const FString FullPath = GetConfigPath(FileName);
	if (!FPaths::FileExists(FullPath))
	{
		return false;
	}

	GConfig->LoadFile(FullPath);
	const bool bRemoved = GConfig->RemoveKey(*Section, *Key, FullPath);
	if (bRemoved)
	{
		GConfig->Flush(false, FullPath);
	}
	return bRemoved;
}
