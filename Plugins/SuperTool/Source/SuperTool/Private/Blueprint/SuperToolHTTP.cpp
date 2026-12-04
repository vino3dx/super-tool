#include "SuperToolHTTP.h"
#include "Core/SuperToolPath.h"
#include "SuperToolCompat.h"
#include "Async/Async.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Modules/ModuleManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureDefines.h"
#include "TextureResource.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 1, 0)
#include "ImageCore.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogSuperToolHTTP, Log, All);

namespace
{
	static constexpr int32 MaxHTTPDownloadBytes = 64 * 1024 * 1024;
	static constexpr int32 MaxHTTPImageBytes = 32 * 1024 * 1024;
	static constexpr int32 MaxHTTPImageDimension = 8192;
	static constexpr int64 MaxHTTPImagePixels = 16777216;
}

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

		return SuperToolPath::ResolveRuntimePath(Path);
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
		OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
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
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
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
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Success(StatusCode));
			}
			else
			{
				const FString Error = FString::Printf(
					TEXT("HTTP 服务器返回非成功状态码 %d / HTTP server returned status code %d."),
					StatusCode, StatusCode);
				UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s (%s)"), *Error, *Self->TargetURL);
				Self->OnFailed.Broadcast(StatusCode, Error, ResponseBody);
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error, StatusCode));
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
		OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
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
		OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
		SetReadyToDestroy();
		return;
	}

	if (TargetSavePath.IsEmpty())
	{
		const FString Error = TEXT("保存路径为空 / Save file path is empty.");
		UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
		OnFailed.Broadcast(0, Error);
		OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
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

#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 4, 0)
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
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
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
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error, StatusCode));
				Self->SetReadyToDestroy();
				return;
			}

			const FString TargetDir = FPaths::GetPath(Self->TargetSavePath);
			if (!TargetDir.IsEmpty())
			{
				IFileManager::Get().MakeDirectory(*TargetDir, true);
			}

			const TArray<uint8>& Content = Response->GetContent();
			if (Content.IsEmpty() || Content.Num() > MaxHTTPDownloadBytes)
			{
				const FString Error = TEXT("下载为空或超过 64 MB 限制 / Download is empty or exceeds the 64 MB limit.");
				Self->OnFailed.Broadcast(StatusCode, Error);
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error, StatusCode));
				Self->SetReadyToDestroy();
				return;
			}
			if (!FFileHelper::SaveArrayToFile(Content, *Self->TargetSavePath))
			{
				const FString Error = FString::Printf(
					TEXT("文件写入磁盘失败: %s / Failed to write downloaded file to disk: %s"),
					*Self->TargetSavePath, *Self->TargetSavePath);
				UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
				Self->OnFailed.Broadcast(StatusCode, Error);
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error, StatusCode));
				Self->SetReadyToDestroy();
				return;
			}

			Self->OnSuccess.Broadcast(Self->TargetSavePath, Content.Num());
			Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Success(StatusCode));
			Self->SetReadyToDestroy();
		});

	if (!Request->ProcessRequest())
	{
		const FString Error = FString::Printf(
			TEXT("无法启动文件下载请求: %s / Failed to start HTTP download request: %s"),
			*TargetURL, *TargetURL);
		UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
		OnFailed.Broadcast(0, Error);
		OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
		SetReadyToDestroy();
	}
}

// ============================================================================
// UHTTPDownloadImageAsyncAction
// ============================================================================

UHTTPDownloadImageAsyncAction* UHTTPDownloadImageAsyncAction::DownloadImageHTTP(
	UObject* WorldContextObject,
	const FString& URL,
	const TMap<FString, FString>& Headers,
	float TimeoutSeconds)
{
	UHTTPDownloadImageAsyncAction* Action = NewObject<UHTTPDownloadImageAsyncAction>();
	Action->CachedWorldContext = WorldContextObject;
	Action->TargetURL = URL.TrimStartAndEnd();
	Action->RequestHeaders = Headers;
	Action->RequestTimeout = TimeoutSeconds;
	return Action;
}

void UHTTPDownloadImageAsyncAction::Activate()
{
	if (CachedWorldContext.IsValid())
	{
		RegisterWithGameInstance(CachedWorldContext.Get());
	}

	if (!SuperToolHTTPInternal::IsValidHttpURL(TargetURL))
	{
		const FString Error = FString::Printf(
			TEXT("非法图片 URL（必须以 http:// 或 https:// 开头）: %s / Invalid image URL: %s"),
			*TargetURL, *TargetURL);
		UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
		OnFailed.Broadcast(0, Error);
		OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
		SetReadyToDestroy();
		return;
	}

	// 在游戏线程获取 ImageWrapper 模块指针供后台线程解码使用
	IImageWrapperModule* ImageModulePtr = &FModuleManager::LoadModuleChecked<IImageWrapperModule>("ImageWrapper");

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

	TWeakObjectPtr<UHTTPDownloadImageAsyncAction> WeakSelf(this);
	Request->OnProcessRequestComplete().BindLambda(
		[WeakSelf, ImageModulePtr](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			UHTTPDownloadImageAsyncAction* Self = WeakSelf.Get();
			if (!Self)
			{
				return;
			}

			if (!bConnectedSuccessfully || !Response.IsValid())
			{
				const FString Error = FString::Printf(
					TEXT("图片下载失败（网络错误或超时）: %s / Image download failed (network error or timeout): %s"),
					*Self->TargetURL, *Self->TargetURL);
				UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
				Self->OnFailed.Broadcast(0, Error);
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
				Self->SetReadyToDestroy();
				return;
			}

			const int32 StatusCode = Response->GetResponseCode();
			if (!EHttpResponseCodes::IsOk(StatusCode))
			{
				const FString Error = FString::Printf(
					TEXT("图片下载失败，服务器返回状态码 %d / Image download failed with HTTP status %d."),
					StatusCode, StatusCode);
				UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s (%s)"), *Error, *Self->TargetURL);
				Self->OnFailed.Broadcast(StatusCode, Error);
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error, StatusCode));
				Self->SetReadyToDestroy();
				return;
			}

			TArray<uint8> ImageBytes = Response->GetContent();
			if (ImageBytes.Num() == 0 || ImageBytes.Num() > MaxHTTPImageBytes)
			{
				const FString Error = ImageBytes.IsEmpty() ? TEXT("下载的图片内容为空 / Downloaded image content is empty.") : TEXT("图片超过 32 MB 限制 / Image exceeds the 32 MB limit.");
				Self->OnFailed.Broadcast(StatusCode, Error);
				Self->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error, StatusCode));
				Self->SetReadyToDestroy();
				return;
			}

			const FString CapturedURL = Self->TargetURL;
			Async(EAsyncExecution::ThreadPool, [WeakSelf, ImageModulePtr, StatusCode, CapturedURL, Bytes = MoveTemp(ImageBytes)]()
			{
				int32 Width = 0;
				int32 Height = 0;
				TArray64<uint8> RawBGRA;
				bool bDecoded = false;

				if (ImageModulePtr)
				{
#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 1, 0)
					FImage DecodedImage;
					if (ImageModulePtr->DecompressImage(Bytes.GetData(), Bytes.Num(), DecodedImage)
						&& DecodedImage.SizeX > 0 && DecodedImage.SizeY > 0)
					{
						if (DecodedImage.Format != ERawImageFormat::BGRA8 || DecodedImage.GammaSpace != EGammaSpace::sRGB)
						{
							DecodedImage.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
						}
						Width = DecodedImage.SizeX;
						Height = DecodedImage.SizeY;
						RawBGRA = MoveTemp(DecodedImage.RawData);
						bDecoded = Width <= MaxHTTPImageDimension && Height <= MaxHTTPImageDimension
							&& static_cast<int64>(Width) * Height <= MaxHTTPImagePixels
							&& RawBGRA.Num() >= static_cast<int64>(Width) * static_cast<int64>(Height) * 4;
					}
#else
					EImageFormat Format = ImageModulePtr->DetectImageFormat(Bytes.GetData(), Bytes.Num());
					if (Format != EImageFormat::Invalid)
					{
						TSharedPtr<IImageWrapper> Wrapper = ImageModulePtr->CreateImageWrapper(Format);
						if (Wrapper.IsValid() && Wrapper->SetCompressed(Bytes.GetData(), Bytes.Num())
							&& Wrapper->GetWidth() > 0 && Wrapper->GetHeight() > 0
							&& Wrapper->GetWidth() <= MaxHTTPImageDimension && Wrapper->GetHeight() <= MaxHTTPImageDimension
							&& static_cast<int64>(Wrapper->GetWidth()) * Wrapper->GetHeight() <= MaxHTTPImagePixels
							&& Wrapper->GetRaw(ERGBFormat::BGRA, 8, RawBGRA))
						{
							Width = Wrapper->GetWidth();
							Height = Wrapper->GetHeight();
							bDecoded = Width > 0 && Height > 0
								&& RawBGRA.Num() >= static_cast<int64>(Width) * static_cast<int64>(Height) * 4;
						}
					}
#endif
				}

				AsyncTask(ENamedThreads::GameThread, [WeakSelf, StatusCode, CapturedURL, bDecoded, Width, Height, MovedBGRA = MoveTemp(RawBGRA)]()
				{
					UHTTPDownloadImageAsyncAction* Target = WeakSelf.Get();
					if (!Target)
					{
						return;
					}

					if (!bDecoded)
					{
						const FString Error = FString::Printf(
							TEXT("网络图片解码失败: %s / Failed to decode downloaded image: %s"),
							*CapturedURL, *CapturedURL);
						UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
						Target->OnFailed.Broadcast(StatusCode, Error);
						Target->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error, StatusCode));
						Target->SetReadyToDestroy();
						return;
					}

					UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
					FTexturePlatformData* PlatformData = Texture ? Texture->GetPlatformData() : nullptr;
					if (!Texture || !PlatformData || PlatformData->Mips.Num() == 0)
					{
						Target->OnFailed.Broadcast(StatusCode, TEXT("创建 Texture2D 失败 / Failed to create Texture2D."));
						Target->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(TEXT("创建 Texture2D 失败 / Failed to create Texture2D."), StatusCode));
						Target->SetReadyToDestroy();
						return;
					}

					Texture->CompressionSettings = TC_VectorDisplacementmap;
					Texture->SRGB = true;
					Texture->NeverStream = true;
					Texture->SetFlags(RF_Transient);

					const int64 ExpectedBytes = static_cast<int64>(Width) * static_cast<int64>(Height) * 4;
					FTexture2DMipMap& Mip = PlatformData->Mips[0];
					void* Dest = Mip.BulkData.Lock(LOCK_READ_WRITE);
					if (!Dest)
					{
						Mip.BulkData.Unlock();
						Target->OnFailed.Broadcast(StatusCode, TEXT("锁定纹理内存失败 / Failed to lock texture mip data."));
						Target->OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(TEXT("锁定纹理内存失败 / Failed to lock texture mip data."), StatusCode));
						Target->SetReadyToDestroy();
						return;
					}

					FMemory::Memcpy(Dest, MovedBGRA.GetData(), ExpectedBytes);
					Mip.BulkData.Unlock();
					Texture->UpdateResource();

					Target->OnSuccess.Broadcast(Texture, Width, Height);
					Target->OnCompleted.Broadcast(FSuperToolAsyncResult::Success(StatusCode));
					Target->SetReadyToDestroy();
				});
			});
		});

	if (!Request->ProcessRequest())
	{
		const FString Error = FString::Printf(
			TEXT("无法启动图片下载请求: %s / Failed to start HTTP image download request: %s"),
			*TargetURL, *TargetURL);
		UE_LOG(LogSuperToolHTTP, Warning, TEXT("%s"), *Error);
		OnFailed.Broadcast(0, Error);
		OnCompleted.Broadcast(FSuperToolAsyncResult::Failure(Error));
		SetReadyToDestroy();
	}
}
