#pragma once

#include "CoreMinimal.h"
#include "Misc/Paths.h"

/**
 * Shared path policy for all adapters.
 *
 * Keeping path resolution here prevents Blueprint and future Verse adapters
 * from implementing subtly different ProjectDir/LaunchDir rules.
 */
namespace SuperToolPath
{
	FORCEINLINE FString GetProjectDirectory()
	{
		return FPaths::ProjectDir();
	}

	FORCEINLINE FString GetRuntimeDirectory()
	{
#if WITH_EDITOR
		return FPaths::ProjectDir();
#else
		return FPaths::LaunchDir();
#endif
	}

	FORCEINLINE FString ResolveProjectPath(const FString& InPath)
	{
		FString Path = InPath.TrimStartAndEnd();
		if (Path.IsEmpty())
		{
			return GetProjectDirectory();
		}

		if (FPaths::IsRelative(Path))
		{
			Path = FPaths::Combine(GetProjectDirectory(), Path);
		}

		FPaths::NormalizeFilename(Path);
		return Path;
	}

	FORCEINLINE FString ResolveRuntimePath(const FString& InPath)
	{
		FString Path = InPath.TrimStartAndEnd();
		if (Path.IsEmpty())
		{
			return GetRuntimeDirectory();
		}

		if (FPaths::IsRelative(Path))
		{
			Path = FPaths::Combine(GetRuntimeDirectory(), Path);
		}

		FPaths::NormalizeFilename(Path);
		return Path;
	}

	FORCEINLINE FString ResolveRuntimeDirectory(const FString& InPath)
	{
		FString Path = ResolveRuntimePath(InPath);
		FPaths::NormalizeDirectoryName(Path);
		return FPaths::ConvertRelativePathToFull(Path);
	}
}
