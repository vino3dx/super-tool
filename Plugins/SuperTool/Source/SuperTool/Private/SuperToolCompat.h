#pragma once

#include "CoreMinimal.h"
#include "Misc/EngineVersionComparison.h"

/**
 * Cross-version compatibility helpers for Unreal Engine 5.0.3 through latest UE 5.x+.
 * UE 5.0.3 至最新 UE 5.x+ 的跨版本兼容辅助宏与工具函数（仅模块内部使用）。
 */

#ifndef SUPERTOOL_UE_VERSION_AT_LEAST
#define SUPERTOOL_UE_VERSION_AT_LEAST(MajorVersion, MinorVersion, PatchVersion) \
	(!UE_VERSION_OLDER_THAN(MajorVersion, MinorVersion, PatchVersion))
#endif

namespace SuperToolCompat
{
	/**
	 * Remove leading elements from a TArray without shrinking its allocation.
	 * Compatible with both UE 5.0-5.4 (bool bAllowShrinking) and UE 5.5+ (EAllowShrinking::No).
	 */
	template <typename ElementType>
	inline void RemoveLeadingNoShrink(TArray<ElementType>& Array, int32 Count)
	{
		if (Count <= 0)
		{
			return;
		}
#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 5, 0)
		Array.RemoveAt(0, Count, EAllowShrinking::No);
#else
		Array.RemoveAt(0, Count, false);
#endif
	}
}
