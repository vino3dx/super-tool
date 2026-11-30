#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Shared/SuperToolResult.h"
#include "SuperToolHTTP.generated.h"

class UTexture2D;

#ifdef DELETE
#undef DELETE
#endif

/**
 * HTTP request method.
 * HTTP 请求方法。
 */
UENUM(BlueprintType)
enum class EHTTPMethod : uint8
{
	/** Retrieve a resource from the server. / 从服务器获取资源。 */
	GET    UMETA(DisplayName = "GET"),
	/** Send a payload to the server. / 向服务器提交数据。 */
	POST   UMETA(DisplayName = "POST"),
	/** Replace the target resource with the payload. / 使用请求体替换目标资源。 */
	PUT    UMETA(DisplayName = "PUT"),
	/** Delete the target resource. / 删除目标资源。 */
	DELETE UMETA(DisplayName = "DELETE"),
	/** Partially update the target resource. / 部分更新目标资源。 */
	PATCH  UMETA(DisplayName = "PATCH"),
	/** Retrieve response headers without a body. / 仅获取响应头，不含响应体。 */
	HEAD   UMETA(DisplayName = "HEAD")
};

/**
 * Wrapper struct for HTTP headers map used in dynamic Blueprint delegates.
 * 用于蓝图动态委托的 HTTP 响应头容器结构体。
 */
USTRUCT(BlueprintType)
struct SUPERTOOL_API FHTTPHeaderMap
{
	GENERATED_BODY()

	/** Key-value map of HTTP headers. / HTTP 头键值对映射。 */
	UPROPERTY(BlueprintReadOnly, Category = "SuperTool|HTTP")
	TMap<FString, FString> Headers;
};

/** Fired when an HTTP request finishes with a 2xx status code. HTTP 请求返回 2xx 状态码时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHTTPRequestSuccessSignature, int32, StatusCode, const FString&, ResponseBody, const FHTTPHeaderMap&, ResponseHeaders);

/** Fired when an HTTP request fails due to network error, invalid URL, or non-2xx status. HTTP 请求失败（网络错误、非法地址或非 2xx 状态码）时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHTTPRequestFailedSignature, int32, StatusCode, const FString&, ErrorMessage, const FString&, ResponseBody);

/** Fired while an HTTP file download makes progress. HTTP 文件下载进度更新时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHTTPDownloadProgressSignature, int32, BytesReceived, int32, ContentLength, float, Progress);

/** Fired when an HTTP file download succeeds and is saved to disk. HTTP 文件下载并保存成功时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHTTPDownloadSuccessSignature, const FString&, SavedFilePath, int32, FileSize);

/** Fired when an HTTP file download fails. HTTP 文件下载失败时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHTTPDownloadFailedSignature, int32, StatusCode, const FString&, ErrorMessage);

/** Fired when an HTTP image download and texture decode succeeds. HTTP 图片下载并解码为 Texture2D 成功时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHTTPDownloadImageSuccessSignature, UTexture2D*, Texture, int32, Width, int32, Height);

/**
 * Async Blueprint node for sending HTTP/HTTPS requests without placing an actor in the level.
 * 异步 HTTP/HTTPS 请求蓝图节点，无需在关卡中放置 Actor，可在任意蓝图中直接调用。
 * 继承关系：UHTTPRequestAsyncAction -> UBlueprintAsyncActionBase。
 * Inheritance: UHTTPRequestAsyncAction -> UBlueprintAsyncActionBase.
 */
UCLASS(meta = (DisplayName = "Send HTTP Request"))
class SUPERTOOL_API UHTTPRequestAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	/** Unified terminal result. Existing OnSuccess/OnFailed events remain available for compatibility. */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FSuperToolAsyncCompletedSignature OnCompleted;
	/**
	 * Fired when the server responds with a 2xx status code.
	 * 服务器返回 2xx 状态码时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FHTTPRequestSuccessSignature OnSuccess;

	/**
	 * Fired when the request fails (invalid URL, timeout, network error, or non-2xx status).
	 * 请求失败（非法 URL、超时、网络错误或非 2xx 状态码）时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FHTTPRequestFailedSignature OnFailed;

	/**
	 * Send an asynchronous HTTP/HTTPS request.
	 * 发送异步 HTTP/HTTPS 请求。
	 *
	 * @param WorldContextObject World context. 世界上下文（蓝图自动传入）。
	 * @param URL Target URL starting with http:// or https://. 目标 URL，必须以 http:// 或 https:// 开头。
	 * @param Headers Optional custom request headers. 可选自定义请求头。
	 * @param Method HTTP verb (GET/POST/PUT/DELETE/PATCH/HEAD). HTTP 请求方法。
	 * @param Body Optional UTF-8 request body (ignored for GET/HEAD if empty). 可选 UTF-8 请求体。
	 * @param ContentType Content-Type header used when Body is non-empty and not overridden in Headers. 当 Body 非空且 Headers 未指定时使用的 Content-Type。
	 * @param TimeoutSeconds Request timeout in seconds (0 uses engine default). 超时时间（秒），0 表示使用引擎默认值。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|HTTP", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Send HTTP Request", AutoCreateRefTerm = "Headers"))
	static UHTTPRequestAsyncAction* SendHTTPRequest(
		UObject* WorldContextObject,
		const FString& URL,
		const TMap<FString, FString>& Headers,
		EHTTPMethod Method = EHTTPMethod::GET,
		const FString& Body = TEXT(""),
		const FString& ContentType = TEXT("application/json"),
		float TimeoutSeconds = 15.0f
	);

	virtual void Activate() override;

private:
	FString TargetURL;
	TMap<FString, FString> RequestHeaders;
	EHTTPMethod RequestMethod = EHTTPMethod::GET;
	FString RequestBody;
	FString RequestContentType;
	float RequestTimeout = 15.0f;

	TWeakObjectPtr<UObject> CachedWorldContext;
};

/**
 * Async Blueprint node for downloading a remote file via HTTP/HTTPS to local disk.
 * 异步 HTTP/HTTPS 文件下载蓝图节点，将远程文件下载并保存到本地磁盘。
 * 继承关系：UHTTPDownloadFileAsyncAction -> UBlueprintAsyncActionBase。
 * Inheritance: UHTTPDownloadFileAsyncAction -> UBlueprintAsyncActionBase.
 */
UCLASS(meta = (DisplayName = "Download File HTTP"))
class SUPERTOOL_API UHTTPDownloadFileAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	/** Unified terminal result. Existing OnSuccess/OnFailed events remain available for compatibility. */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FSuperToolAsyncCompletedSignature OnCompleted;
	/**
	 * Fired periodically as download bytes arrive.
	 * 下载过程中周期性触发进度更新。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FHTTPDownloadProgressSignature OnProgress;

	/**
	 * Fired when the file is downloaded and written to disk.
	 * 文件下载并写入磁盘成功时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FHTTPDownloadSuccessSignature OnSuccess;

	/**
	 * Fired when the download or file write fails.
	 * 下载失败或写盘失败时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FHTTPDownloadFailedSignature OnFailed;

	/**
	 * Download a file from an HTTP/HTTPS URL and save it to disk.
	 * 从 HTTP/HTTPS 地址下载文件并保存到磁盘。
	 *
	 * @param WorldContextObject World context. 世界上下文（蓝图自动传入）。
	 * @param URL Remote file URL starting with http:// or https://. 远程文件地址，必须以 http:// 或 https:// 开头。
	 * @param SaveFilePath Absolute path or path relative to ProjectDir (Editor) / LaunchDir (Packaged). 本地保存路径，支持绝对路径或相对路径。
	 * @param Headers Optional custom request headers. 可选自定义请求头。
	 * @param TimeoutSeconds Request timeout in seconds (0 uses engine default). 超时时间（秒），0 表示使用引擎默认值。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|HTTP", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Download File HTTP", AutoCreateRefTerm = "Headers"))
	static UHTTPDownloadFileAsyncAction* DownloadFileHTTP(
		UObject* WorldContextObject,
		const FString& URL,
		const FString& SaveFilePath,
		const TMap<FString, FString>& Headers,
		float TimeoutSeconds = 60.0f
	);

	virtual void Activate() override;

private:
	FString TargetURL;
	FString TargetSavePath;
	TMap<FString, FString> RequestHeaders;
	float RequestTimeout = 60.0f;

	TWeakObjectPtr<UObject> CachedWorldContext;
};

/**
 * Async Blueprint node for downloading a remote image via HTTP/HTTPS and decoding it into a Texture2D off the game thread.
 * 异步 HTTP/HTTPS 图片下载蓝图节点：下载网络图片并在后台线程解码，返回可直接用于 UI/材质的 Texture2D。
 * 继承关系：UHTTPDownloadImageAsyncAction -> UBlueprintAsyncActionBase。
 * Inheritance: UHTTPDownloadImageAsyncAction -> UBlueprintAsyncActionBase.
 */
UCLASS(meta = (DisplayName = "Download Image As Texture"))
class SUPERTOOL_API UHTTPDownloadImageAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	/** Unified terminal result. Existing OnSuccess/OnFailed events remain available for compatibility. */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FSuperToolAsyncCompletedSignature OnCompleted;
	/** Fired when the image is downloaded and decoded into a Texture2D. 图片下载并解码成功时触发。 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FHTTPDownloadImageSuccessSignature OnSuccess;

	/** Fired when the download or image decoding fails. 下载或图片解码失败时触发。 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|HTTP")
	FHTTPDownloadFailedSignature OnFailed;

	/**
	 * Download an image (PNG/JPG/JPEG/BMP/TGA) from an HTTP/HTTPS URL and decode it into a Texture2D.
	 * 从 HTTP/HTTPS 地址异步下载图片并解码为 Texture2D（后台解码，不阻塞游戏线程）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|HTTP", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Download Image As Texture", AutoCreateRefTerm = "Headers"))
	static UHTTPDownloadImageAsyncAction* DownloadImageHTTP(
		UObject* WorldContextObject,
		const FString& URL,
		const TMap<FString, FString>& Headers,
		float TimeoutSeconds = 30.0f
	);

	virtual void Activate() override;

private:
	FString TargetURL;
	TMap<FString, FString> RequestHeaders;
	float RequestTimeout = 30.0f;

	TWeakObjectPtr<UObject> CachedWorldContext;
};
