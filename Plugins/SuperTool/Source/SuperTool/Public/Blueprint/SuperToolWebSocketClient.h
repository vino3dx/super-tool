#pragma once

#include "CoreMinimal.h"
#include "SuperToolActor.h"
#include "SuperToolWebSocketClient.generated.h"

class IWebSocket;

/**
 * Fired when the WebSocket connection is established.
 * WebSocket 连接建立成功时触发。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FWebSocketConnectedSignature);

/**
 * Fired when a text message is received.
 * 收到文本消息时触发。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWebSocketMessageSignature, const FString&, Message);

/**
 * Fired when the connection is closed by the server or the network.
 * 连接被服务端或网络关闭时触发。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FWebSocketClosedSignature, int32, StatusCode, const FString&, Reason, bool, bWasClean);

/**
 * Fired when a WebSocket error occurs.
 * WebSocket 发生错误时触发。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWebSocketErrorSignature, const FString&, ErrorMessage);

/**
 * Fired before an automatic reconnect attempt starts.
 * 自动断线重连尝试启动时触发。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWebSocketReconnectingSignature, int32, AttemptNumber);

/**
 * Lightweight WebSocket client actor with Blueprint events.
 * 轻量 WebSocket 客户端 Actor，提供蓝图节点与事件。
 *
 * Usage / 用法：Spawn or place the actor -> Connect WebSocket -> Send WebSocket Text.
 * 放置或生成 Actor -> Connect WebSocket -> Send WebSocket Text；Actor 销毁或关卡结束时自动断开。
 * 继承关系：ASuperToolWebSocketClient -> ASuperToolActor -> AActor。
 * Inheritance: ASuperToolWebSocketClient -> ASuperToolActor -> AActor.
 */
UCLASS(Blueprintable, meta = (DisplayName = "SuperTool WebSocket Client"))
class SUPERTOOL_API ASuperToolWebSocketClient : public ASuperToolActor
{
	GENERATED_BODY()

public:
	ASuperToolWebSocketClient();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void BeginDestroy() override;

public:
	/**
	 * Whether the connection is established.
	 * 连接是否已建立。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "SuperTool|WebSocket")
	bool bIsConnected = false;

	/**
	 * Whether a connection attempt is in progress.
	 * 是否正在连接中。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "SuperTool|WebSocket")
	bool bIsConnecting = false;

	/**
	 * Start connecting to a WebSocket server. Calling it again closes the previous connection first.
	 * 开始连接 WebSocket 服务器。重复调用会先关闭旧连接。
	 *
	 * @param URL WebSocket URL, must start with ws:// or wss://. WebSocket 地址，必须以 ws:// 或 wss:// 开头。
	 * @return True when the connection attempt has started; wait for On WebSocket Connected. 连接请求已发出返回 true，连接成功请等待 On WebSocket Connected 事件。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|WebSocket", meta = (DisplayName = "Connect WebSocket"))
	bool ConnectWebSocket(const FString& URL);

	/**
	 * Start connecting to a WebSocket server with custom upgrade headers (e.g. Authorization token) and optional sub-protocol.
	 * 使用自定义握手请求头（如 Authorization Token）和可选子协议连接 WebSocket 服务器。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|WebSocket", meta = (DisplayName = "Connect WebSocket With Headers", AutoCreateRefTerm = "Headers"))
	bool ConnectWebSocketWithHeaders(const FString& URL, const TMap<FString, FString>& Headers, const FString& Protocol = TEXT(""));

	/**
	 * Close the connection. Does not fire On WebSocket Closed and cancels any scheduled auto-reconnect.
	 * 关闭连接，不会触发 On WebSocket Closed 事件，并自动取消已计划的自动重连。
	 *
	 * @param CloseCode WebSocket close code, 1000 means normal closure. 关闭码，1000 表示正常关闭。
	 * @param Reason Close reason text. 关闭原因文本。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|WebSocket", meta = (DisplayName = "Disconnect WebSocket"))
	void DisconnectWebSocket(int32 CloseCode = 1000, const FString& Reason = TEXT("Client disconnect"));

	/**
	 * Send a UTF-8 text message.
	 * 发送 UTF-8 文本消息。
	 *
	 * @param Message Text to send. 要发送的文本。
	 * @return True when the message was handed to the socket. 消息已提交给 Socket 返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|WebSocket", meta = (DisplayName = "Send WebSocket Text"))
	bool SendWebSocketText(const FString& Message);

	/**
	 * Send a binary WebSocket frame from a raw byte array.
	 * 发送二进制字节数组消息帧。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|WebSocket", meta = (DisplayName = "Send WebSocket Bytes"))
	bool SendWebSocketBytes(const TArray<uint8>& Data);

	/**
	 * Parse a HEX string (e.g. "01 0A FF" or "010AFF") and send it as a binary WebSocket frame.
	 * 解析十六进制字符串（如 "01 0A FF" 或 "010AFF"）并以二进制帧发送。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|WebSocket", meta = (DisplayName = "Send WebSocket Hex"))
	bool SendWebSocketHex(const FString& HexString);

	/**
	 * Configure automatic reconnection after unexpected disconnects or connection errors.
	 * 配置意外断线或连接失败后的自动重连策略（MaxRetryAttempts = 0 表示无限重试）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|WebSocket", meta = (DisplayName = "Set WebSocket Auto Reconnect"))
	void SetAutoReconnect(bool bEnable, float RetryIntervalSeconds = 3.0f, int32 MaxRetryAttempts = 0);

	/**
	 * Whether the connection is established.
	 * 连接是否已建立。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|WebSocket", meta = (DisplayName = "Is WebSocket Connected"))
	bool IsWebSocketConnected() const;

	/**
	 * Get the URL of the current or last connection.
	 * 获取当前或最近一次连接的 URL。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|WebSocket", meta = (DisplayName = "Get WebSocket URL"))
	FString GetWebSocketURL() const;

	/**
	 * Get the last WebSocket error message; cleared after a successful operation.
	 * 获取最近一次 WebSocket 错误信息，成功操作后自动清除。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|WebSocket", meta = (DisplayName = "Get Last WebSocket Error"))
	FString GetLastWebSocketError() const;

	/**
	 * Fired when the connection is established.
	 * 连接建立成功时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|WebSocket")
	FWebSocketConnectedSignature OnWebSocketConnected;

	/**
	 * Fired when a text message is received.
	 * 收到文本消息时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|WebSocket")
	FWebSocketMessageSignature OnWebSocketMessage;

	/**
	 * Fired when the connection is closed by the server or the network. You can reconnect inside this event.
	 * 连接被服务端或网络关闭时触发，可在此事件中直接重连。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|WebSocket")
	FWebSocketClosedSignature OnWebSocketClosed;

	/**
	 * Fired when a WebSocket error occurs (including connection failure).
	 * WebSocket 发生错误（包括连接失败）时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|WebSocket")
	FWebSocketErrorSignature OnWebSocketError;

	/**
	 * Fired right before an automatic reconnect attempt starts.
	 * 自动重连尝试开始前触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|WebSocket")
	FWebSocketReconnectingSignature OnWebSocketReconnecting;

private:
	/** Internal connect helper shared by manual connect and auto-reconnect. 供手动连接与自动重连共用的内部连接实现。 */
	bool ConnectInternal(const FString& URL, const TMap<FString, FString>& Headers, const FString& Protocol, bool bResetRetryCount);

	/** Schedule an automatic reconnect timer if enabled. 如已启用自动重连则安排定时重试。 */
	void TryScheduleReconnect();

	/** Cancel any pending reconnect timer. 取消挂起的自动重连定时器。 */
	void CancelReconnectTimer();

	/** Timer callback for automatic reconnect. 自动重连定时器回调。 */
	void HandleReconnectTimer();

	/** Native socket callbacks. Socket 原生回调。 */
	void HandleConnected();
	void HandleMessage(const FString& Message);
	void HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean);
	void HandleConnectionError(const FString& ErrorMessage);

	/** Unbind native delegates and release the socket. 解绑原生委托并释放 Socket。 */
	void ReleaseSocket(bool bRequestClose, int32 CloseCode, const FString& Reason);

	/** Store and broadcast the error. 记录并广播错误。 */
	void ReportError(const FString& InError);

	/** URL, protocol, and headers of the current or last connection. 当前或最近一次连接的 URL、子协议与请求头。 */
	FString ConnectionURL;
	FString ConnectionProtocol;
	TMap<FString, FString> ConnectionHeaders;

	/** Auto-reconnect configuration and state. 自动重连配置与状态。 */
	bool bAutoReconnectEnabled = false;
	float AutoReconnectInterval = 3.0f;
	int32 AutoReconnectMaxAttempts = 0;
	int32 CurrentReconnectAttempt = 0;
	FTimerHandle ReconnectTimerHandle;

	/** Last error message. 最近一次错误信息。 */
	FString LastError;

	/** Client socket. 客户端 Socket。 */
	TSharedPtr<IWebSocket> Socket;

	/** Bound delegate handles, removed before the socket is released. 已绑定的委托句柄，释放 Socket 前移除。 */
	FDelegateHandle ConnectedDelegateHandle;
	FDelegateHandle MessageDelegateHandle;
	FDelegateHandle ClosedDelegateHandle;
	FDelegateHandle ErrorDelegateHandle;
};
