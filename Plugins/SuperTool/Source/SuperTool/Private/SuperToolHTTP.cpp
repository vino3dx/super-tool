#include "SuperToolHTTP.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Runtime/Launch/Resources/Version.h"

DEFINE_LOG_CATEGORY_STATIC(LogSuperToolHTTP, Log, All);

namespace SuperToolHTTPInternal
{
	static FString MethodToVerb(EHTTPMethod Method)
	{
		switch (Method)
		{
		case EHTTPMethod::GET:    return TEXT("GET");
		case EHTTPMethod::POST:   return TEXT("POST");
		case EHTTPMethod::PUT:    return TEXT("PUT");
		case EHTTPMethod::DELETE: return TEXT("DELETE");
		case EHTTPMethod::PATCH:  return TEXT("PATCH");
		case EHTTPMethod::HEAD:   return TEXT("HEAD");
		default:                  return TEXT("GET");
		}
	}

	static bool IsValidHttpURL(const FString& URL)
	{
		const FString Trimmed = URL.TrimStartAndEnd();
		return Trimmed.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase)
			|| Trimmed.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase);
	}

	static TMap<FString, FString> ParseResponseHeaders(const FHttpResponsePtr& Response)
	{
		TMap<FString, FString> Result;
		if (!Response.IsValid())
		{
			return Result;
		}

		const TArray<FString> RawHeaders = Response->GetAllHeaders();
		for (const FString& Line : RawHeaders)
		{
			FString Key;
			FString Value;
			if (Line.Split(TEXT(":"), &Key, &Value))
			{
				Key.TrimStartAndEndInline();
				Value.TrimStartAndEndInline();
				if (!Key.IsEmpty())
				{
					Result.Add(Key, Value);
				}
			}
		}
		return Result;
	}

	static FString ResolveSavePath(const FString& InPath)
	{
		FString Path = InPath.TrimStartAndEnd();
		if (Path.IsEmpty())
		{
			return FString();
		}

		if (FPaths::IsRelative(Path))
		{
#if WITH_EDITOR
			const FString BaseDir = FPaths::ProjectDir();
#else
			const FString BaseDir = FPaths::LaunchDir();
#endif
			Path = FPaths::Combine(BaseDir, Path);
		}

		FPaths::NormalizeFilename(Path);
		return Path;
	}
}

// ============================================================================
// UHTTPRequestAsyncAction
// ============================================================================

UHTTPRequestAsyncAction* UHTTPRequestAsyncAction::SendHTTPRequest(
	UObject* WorldContextObject,
	const FString& URL,
	const TMap<FString, FString>& Headers,
	EHTTPMethod Method,
	const FString& Body,
	const FString& ContentType,
	float TimeoutSeconds)
{
	UHTTPRequestAsyncAction* Action = NewObject<UHTTPRequestAsyncAction>();
	Action->CachedWorldContext = WorldContextObject;
	Action->TargetURL = URL.TrimStartAndEnd();
	Action->RequestHeaders = Headers;
	Action->RequestMethod = Method;
	Action->RequestBody = Body;
	Action->RequestContentType = ContentType.TrimStartAndEnd();
	Action->RequestTimeout = TimeoutSeconds;
	return Action;
}

void UHTTPRequestAsyncAction::Activate()
{
	if (CachedWorldContext.IsValid())
	{
		RegisterWithGameInstance(CachedWorldContext.Get());
	}

	if (!SuperToolHTTPInternal::IsValidHttpURL(TargetURL))
	{
		const FString Error = FString::Printf(
			TEXT("非法 HTTP URL（必须以 http:// 或 https:// 开头）: %s / Invalid HTTP URL (must start with http:// or https://): %s"),
			*TargetURL, *TargetURL);
		UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
		OnFailed.Broadcast(0, Error, FString());
		SetReadyToDestroy();
		return;
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(TargetURL);
	Request->SetVerb(SuperToolHTTPInternal::MethodToVerb(RequestMethod));

	if (RequestTimeout > 0.0f)
	{
		Request->SetTimeout(RequestTimeout);
	}

	bool bHasContentTypeHeader = false;
	for (const TPair<FString, FString>& Pair : RequestHeaders)
	{
		if (!Pair.Key.IsEmpty())
		{
			Request->SetHeader(Pair.Key, Pair.Value);
			if (Pair.Key.Equals(TEXT("Content-Type"), ESearchCase::IgnoreCase))
			{
				bHasContentTypeHeader = true;
			}
		}
	}

	if (!RequestBody.IsEmpty())
	{
		if (!bHasContentTypeHeader && !RequestContentType.IsEmpty())
		{
			Request->SetHeader(TEXT("Content-Type"), RequestContentType);
		}
		Request->SetContentAsString(RequestBody);
	}

	TWeakObjectPtr<UHTTPRequestAsyncAction> WeakSelf(this);
	Request->OnProcessRequestComplete().BindLambda(
		[WeakSelf](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			UHTTPRequestAsyncAction* Self = WeakSelf.Get();
			if (!Self)
			{
				return;
			}

			if (!bConnectedSuccessfully || !Response.IsValid())
			{
				const FString Error = FString::Printf(
					TEXT("HTTP 请求失败（网络错误或超时）: %s / HTTP request failed (network error or timeout): %s"),
					*Self->TargetURL, *Self->TargetURL);
				UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
				Self->OnFailed.Broadcast(0, Error, FString());
				Self->SetReadyToDestroy();
				return;
			}

			const int32 StatusCode = Response->GetResponseCode();
			const FString ResponseBody = Response->GetContentAsString();

			if (EHttpResponseCodes::IsOk(StatusCode))
			{
				FHTTPHeaderMap HeaderWrapper;
				HeaderWrapper.Headers = SuperToolHTTPInternal::ParseResponseHeaders(Response);
				Self->OnSuccess.Broadcast(StatusCode, ResponseBody, HeaderWrapper);
			}
			else
			{
				const FString Error = FString::Printf(
					TEXT("HTTP 服务器返回非成功状态码 %d / HTTP server returned status code %d."),
					StatusCode, StatusCode);
				UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s (%s)"), *Error, *Self->TargetURL);
				Self->OnFailed.Broadcast(StatusCode, Error, ResponseBody);
			}

			Self->SetReadyToDestroy();
		});

	if (!Request->ProcessRequest())
	{
		const FString Error = FString::Printf(
			TEXT("无法启动 HTTP 请求: %s / Failed to start HTTP request: %s"),
			*TargetURL, *TargetURL);
		UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
		OnFailed.Broadcast(0, Error, FString());
		SetReadyToDestroy();
	}
}

// ============================================================================
// UHTTPDownloadFileAsyncAction
// ============================================================================

UHTTPDownloadFileAsyncAction* UHTTPDownloadFileAsyncAction::DownloadFileHTTP(
	UObject* WorldContextObject,
	const FString& URL,
	const FString& SaveFilePath,
	const TMap<FString, FString>& Headers,
	float TimeoutSeconds)
{
	UHTTPDownloadFileAsyncAction* Action = NewObject<UHTTPDownloadFileAsyncAction>();
	Action->CachedWorldContext = WorldContextObject;
	Action->TargetURL = URL.TrimStartAndEnd();
	Action->TargetSavePath = SuperToolHTTPInternal::ResolveSavePath(SaveFilePath);
	Action->RequestHeaders = Headers;
	Action->RequestTimeout = TimeoutSeconds;
	return Action;
}

void UHTTPDownloadFileAsyncAction::Activate()
{
	if (CachedWorldContext.IsValid())
	{
		RegisterWithGameInstance(CachedWorldContext.Get());
	}

	if (!SuperToolHTTPInternal::IsValidHttpURL(TargetURL))
	{
		const FString Error = FString::Printf(
			TEXT("非法下载 URL（必须以 http:// 或 https:// 开头）: %s / Invalid download URL: %s"),
			*TargetURL, *TargetURL);
		UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
		OnFailed.Broadcast(0, Error);
		SetReadyToDestroy();
		return;
	}

	if (TargetSavePath.IsEmpty())
	{
		const FString Error = TEXT("保存路径为空 / Save file path is empty.");
		UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
		OnFailed.Broadcast(0, Error);
		SetReadyToDestroy();
		return;
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(TargetURL);
	Request->SetVerb(TEXT("GET"));

	if (RequestTimeout > 0.0f)
	{
		Request->SetTimeout(RequestTimeout);
	}

	for (const TPair<FString, FString>& Pair : RequestHeaders)
	{
		if (!Pair.Key.IsEmpty())
		{
			Request->SetHeader(Pair.Key, Pair.Value);
		}
	}

	TWeakObjectPtr<UHTTPDownloadFileAsyncAction> WeakSelf(this);

#if ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 4)
	Request->OnRequestProgress64().BindLambda(
		[WeakSelf](FHttpRequestPtr Req, uint64 /*BytesSent*/, uint64 BytesReceived)
		{
			UHTTPDownloadFileAsyncAction* Self = WeakSelf.Get();
			if (!Self)
			{
				return;
			}

			int32 ContentLength = 0;
			if (Req.IsValid() && Req->GetResponse().IsValid())
			{
				ContentLength = static_cast<int32>(FMath::Min<uint64>(Req->GetResponse()->GetContentLength(), MAX_int32));
			}

			const int32 ReceivedClamped = static_cast<int32>(FMath::Min<uint64>(BytesReceived, MAX_int32));
			const float Progress = (ContentLength > 0)
				? FMath::Clamp(static_cast<float>(BytesReceived) / static_cast<float>(ContentLength), 0.0f, 1.0f)
				: 0.0f;

			Self->OnProgress.Broadcast(ReceivedClamped, ContentLength, Progress);
		});
#else
	Request->OnRequestProgress().BindLambda(
		[WeakSelf](FHttpRequestPtr Req, int32 /*BytesSent*/, int32 BytesReceived)
		{
			UHTTPDownloadFileAsyncAction* Self = WeakSelf.Get();
			if (!Self)
			{
				return;
			}

			int32 ContentLength = 0;
			if (Req.IsValid() && Req->GetResponse().IsValid())
			{
				ContentLength = static_cast<int32>(Req->GetResponse()->GetContentLength());
			}

			const float Progress = (ContentLength > 0)
				? FMath::Clamp(static_cast<float>(BytesReceived) / static_cast<float>(ContentLength), 0.0f, 1.0f)
				: 0.0f;

			Self->OnProgress.Broadcast(BytesReceived, ContentLength, Progress);
		});
#endif

	Request->OnProcessRequestComplete().BindLambda(
		[WeakSelf](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			UHTTPDownloadFileAsyncAction* Self = WeakSelf.Get();
			if (!Self)
			{
				return;
			}

			if (!bConnectedSuccessfully || !Response.IsValid())
			{
				const FString Error = FString::Printf(
					TEXT("文件下载失败（网络错误或超时）: %s / File download failed (network error or timeout): %s"),
					*Self->TargetURL, *Self->TargetURL);
				UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
				Self->OnFailed.Broadcast(0, Error);
				Self->SetReadyToDestroy();
				return;
			}

			const int32 StatusCode = Response->GetResponseCode();
			if (!EHttpResponseCodes::IsOk(StatusCode))
			{
				const FString Error = FString::Printf(
					TEXT("文件下载失败，服务器返回状态码 %d / File download failed with HTTP status %d."),
					StatusCode, StatusCode);
				UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s (%s)"), *Error, *Self->TargetURL);
				Self->OnFailed.Broadcast(StatusCode, Error);
				Self->SetReadyToDestroy();
				return;
			}

			const FString TargetDir = FPaths::GetPath(Self->TargetSavePath);
			if (!TargetDir.IsEmpty())
			{
				IFileManager::Get().MakeDirectory(*TargetDir, true);
			}

			const TArray<uint8>& Content = Response->GetContent();
			if (!FFileHelper::SaveArrayToFile(Content, *Self->TargetSavePath))
			{
				const FString Error = FString::Printf(
					TEXT("文件写入磁盘失败: %s / Failed to write downloaded file to disk: %s"),
					*Self->TargetSavePath, *Self->TargetSavePath);
				UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
				Self->OnFailed.Broadcast(StatusCode, Error);
				Self->SetReadyToDestroy();
				return;
			}

			Self->OnSuccess.Broadcast(Self->TargetSavePath, Content.Num());
			Self->SetReadyToDestroy();
		});

	if (!Request->ProcessRequest())
	{
		const FString Error = FString::Printf(
			TEXT("无法启动文件下载请求: %s / Failed to start HTTP download request: %s"),
			*TargetURL, *TargetURL);
		UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
		OnFailed.Broadcast(0, Error);
		SetReadyToDestroy();
	}
}
