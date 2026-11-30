#pragma once

#include "CoreMinimal.h"

/**
 * Engine-facing but script-language-neutral data format used by SuperTool's
 * networking and serial transports. Blueprint keeps its existing
 * EUDPDataFormat enum; adapters may convert by value without changing the
 * public Blueprint API.
 */
enum class ESuperToolDataFormat : uint8
{
	UTF8 = 0,
	ANSI = 1,
	ASCII = 2,
	HEX = 3
};

/** Common lifecycle state for future Verse/task adapters. */
enum class ESuperToolOperationState : uint8
{
	Idle,
	Running,
	Succeeded,
	Failed,
	TimedOut,
	Canceled
};

/**
 * Stable result envelope for non-Blueprint adapters.
 * Blueprint currently uses FSuperToolAsyncResult for compatibility; future
 * adapters can convert this value without depending on USTRUCT reflection.
 */
struct SUPERTOOLCORE_API FSuperToolCoreResult
{
	ESuperToolOperationState State = ESuperToolOperationState::Idle;
	int32 Code = 0;
	FString ErrorMessage;

	bool IsSuccess() const
	{
		return State == ESuperToolOperationState::Succeeded;
	}
};
