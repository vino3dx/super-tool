#pragma once

#include "CoreMinimal.h"
#include "SuperToolResult.generated.h"

/** Common terminal state for asynchronous SuperTool Blueprint nodes. */
UENUM(BlueprintType)
enum class ESuperToolAsyncStatus : uint8
{
	Succeeded UMETA(DisplayName = "Succeeded"),
	Failed    UMETA(DisplayName = "Failed"),
	TimedOut  UMETA(DisplayName = "Timed Out"),
	Canceled  UMETA(DisplayName = "Canceled")
};

/** Common result payload for asynchronous SuperTool Blueprint nodes. */
USTRUCT(BlueprintType)
struct SUPERTOOL_API FSuperToolAsyncResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Async")
	ESuperToolAsyncStatus Status = ESuperToolAsyncStatus::Failed;

	/** HTTP status code, process exit code, or 0 when not applicable. */
	UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Async")
	int32 Code = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Async")
	FString ErrorMessage;

	UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Async")
	bool bSuccess = false;

	static FSuperToolAsyncResult Success(int32 InCode = 0)
	{
		FSuperToolAsyncResult Result;
		Result.Status = ESuperToolAsyncStatus::Succeeded;
		Result.Code = InCode;
		Result.bSuccess = true;
		return Result;
	}

	static FSuperToolAsyncResult Failure(const FString& InMessage, int32 InCode = 0, ESuperToolAsyncStatus InStatus = ESuperToolAsyncStatus::Failed)
	{
		FSuperToolAsyncResult Result;
		Result.Status = InStatus;
		Result.Code = InCode;
		Result.ErrorMessage = InMessage;
		return Result;
	}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSuperToolAsyncCompletedSignature, const FSuperToolAsyncResult&, Result);
