#pragma once

#include "CoreMinimal.h"
#include "SuperToolActor.h"
#include "UDP.h"
#include "TCPClient.generated.h"

class FSocket;
class FInternetAddr;

/**
 * How the TCP byte stream is split into messages.
 * TCP 字节流的消息拆分方式。
 */
UENUM(BlueprintType)
enum class ETCPMessageFraming : uint8
{
	/** Deliver data as it arrives; one message may be split or merged. / 收到多少数据就触发多少，一条消息可能被拆分或合并。 */
	None    UMETA(DisplayName = "None (Raw Stream)"),
	/** One event per line ending with LF; a trailing CR is removed. / 按换行符 LF 拆分，每行触发一次，自动去掉行尾 CR。 */
	NewLine UMETA(DisplayName = "New Line (LF)")
};

/** Fired when the connection is established. 连接建立成功时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FTCPConnectedSignature);

/** Fired when data is received. 收到数据时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTCPDataReceivedSignature, const FString&, Message);

/** Fired when raw bytes are received. 收到原始字节数据时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTCPBytesReceivedSignature, const TArray<uint8>&, Data);

/** Fired when the connection is closed by the server or the network. 连接被服务端或网络断开时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTCPDisconnectedSignature, const FString&, Reason);

/** Fired when a TCP error occurs. TCP 发生错误时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTCPErrorSignature, const FString&, ErrorMessage);

/** Fired right before an automatic reconnect attempt starts. 自动断线重连尝试开始前触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTCPReconnectingSignature, int32, AttemptNumber);

/**
 * Lightweight TCP client actor. Non-blocking, no extra threads, polled only while connecting or connected.
 * 轻量 TCP 客户端 Actor：非阻塞、不创建额外线程，仅在连接中 / 已连接时轮询。
 *
 * Usage / 用法：Connect TCP -> On TCP Connected -> Send TCP / On TCP Data Received。
 * 继承关系：ATCPClient -> ASuperToolActor -> AActor。
 * Inheritance: ATCPClient -> ASuperToolActor -> AActor.
 */
UCLASS(Blueprintable, meta = (DisplayName = "SuperTool TCP Client"))
class SUPERTOOL_API ATCPClient : public ASuperToolActor
{
	GENERATED_BODY()

public:
	ATCPClient();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void BeginDestroy() override;

public:
	/**
	 * Whether the connection is established.
	 * 连接是否已建立。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "SuperTool|TCP")
	bool bIsConnected = false;

	/**
	 * Whether a connection attempt is in progress.
	 * 是否正在连接中。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "SuperTool|TCP")
	bool bIsConnecting = false;

	/**
	 * Start connecting to a TCP server. Calling it again closes the previous connection first.
	 * 开始连接 TCP 服务器。重复调用会先关闭旧连接。
	 *
	 * @param Host Server IPv4 address or host name, e.g. 127.0.0.1 / localhost. 服务器 IPv4 地址或域名。
	 * @param Port Server port, range 1-65535. 服务器端口，范围 1-65535。
	 * @param DataFormat Format used to decode received data. 接收数据的解码格式。
	 * @param Framing How received data is split into messages. 接收数据的拆分方式。
	 * @param ConnectTimeout Seconds to wait before giving up. 连接超时秒数。
	 * @return True when the connection attempt has started; wait for On TCP Connected. 连接请求已发出返回 true，连接成功请等待 On TCP Connected 事件。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|TCP", meta = (DisplayName = "Connect TCP"))
	bool ConnectTCP(const FString& Host, int32 Port, EUDPDataFormat DataFormat = EUDPDataFormat::UTF8, ETCPMessageFraming Framing = ETCPMessageFraming::None, float ConnectTimeout = 5.0f);

	/**
	 * Close the connection. Does not fire On TCP Disconnected.
	 * 关闭连接，不会触发 On TCP Disconnected 事件。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|TCP", meta = (DisplayName = "Disconnect TCP"))
	void DisconnectTCP();

	/**
	 * Send a string. Data that cannot be sent immediately is queued and flushed automatically.
	 * 发送字符串；无法立即发出的数据会进入队列并自动续发。
	 *
	 * @param Message Text to send. 要发送的文本。
	 * @param DataFormat Encoding used for the payload. 负载编码格式。
	 * @param bAppendNewLine Append a line feed (LF) after the message, useful with line-based servers. 在末尾追加换行符（LF），适合按行通信的服务。
	 * @return True when the data was sent or queued. 数据已发送或已入队返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|TCP", meta = (DisplayName = "Send TCP"))
	bool SendTCP(const FString& Message, EUDPDataFormat DataFormat = EUDPDataFormat::UTF8, bool bAppendNewLine = false);

	/**
	 * Send a raw byte array. Data that cannot be sent immediately is queued and flushed automatically.
	 * 发送原始二进制字节数组；无法立即发出的数据会进入队列并自动续发。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|TCP", meta = (DisplayName = "Send TCP Bytes"))
	bool SendTCPBytes(const TArray<uint8>& Data);

	/**
	 * Configure automatic reconnection after unexpected disconnects or connection failures.
	 * 配置意外断线或连接失败后的自动重连策略（MaxRetryAttempts = 0 表示无限重试）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|TCP", meta = (DisplayName = "Set TCP Auto Reconnect"))
	void SetAutoReconnect(bool bEnable, float RetryIntervalSeconds = 3.0f, int32 MaxRetryAttempts = 0);

	/**
	 * Whether the connection is established.
	 * 连接是否已建立。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|TCP", meta = (DisplayName = "Is TCP Connected"))
	bool IsTCPConnected() const;

	/**
	 * Get the last TCP error message; cleared after a successful operation.
	 * 获取最近一次 TCP 错误信息，成功操作后自动清除。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|TCP", meta = (DisplayName = "Get Last TCP Error"))
	FString GetLastTCPError() const;

	/**
	 * Fired when the connection is established.
	 * 连接建立成功时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|TCP")
	FTCPConnectedSignature OnTCPConnected;

	/**
	 * Fired when data is received.
	 * 收到数据时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|TCP")
	FTCPDataReceivedSignature OnTCPDataReceived;

	/**
	 * Fired when raw bytes are received (respects Framing; zero overhead when unbound).
	 * 收到原始字节数据时触发（受 Framing 拆分方式影响；未绑定时无额外开销）。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|TCP")
	FTCPBytesReceivedSignature OnTCPBytesReceived;

	/**
	 * Fired when the connection is closed by the server or the network. You can reconnect inside this event.
	 * 连接被服务端或网络断开时触发，可在此事件中直接重连。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|TCP")
	FTCPDisconnectedSignature OnTCPDisconnected;

	/**
	 * Fired when a TCP error occurs (including connection failure and timeout).
	 * TCP 发生错误（包括连接失败与超时）时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|TCP")
	FTCPErrorSignature OnTCPError;

	/**
	 * Fired right before an automatic reconnect attempt starts.
	 * 自动重连尝试开始前触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|TCP")
	FTCPReconnectingSignature OnTCPReconnecting;

private:
	/** Internal connect helper shared by manual connect and auto-reconnect. 供手动连接与自动重连共用的内部连接实现。 */
	bool ConnectInternal(const FString& Host, int32 Port, EUDPDataFormat DataFormat, ETCPMessageFraming Framing, float ConnectTimeout, bool bResetRetryCount);

	/** Schedule an automatic reconnect timer if enabled. 如已启用自动重连则安排定时重试。 */
	void TryScheduleReconnect();

	/** Cancel any pending reconnect timer. 取消挂起的自动重连定时器。 */
	void CancelReconnectTimer();

	/** Timer callback for automatic reconnect. 自动重连定时器回调。 */
	void HandleReconnectTimer();

	/** Deliver one chunk to Blueprint string/bytes events. 将一个数据块派发给蓝图事件。 */
	void DispatchChunk(const uint8* Data, int32 Num);

	/** Create the socket and start a non-blocking connect. 创建 Socket 并发起非阻塞连接。 */
	void BeginSocketConnect(const TSharedRef<FInternetAddr>& Address);

	/** Timer callback. 定时器回调。 */
	void Poll();

	/** Check whether the pending connect finished. 检查非阻塞连接是否完成。 */
	void PollConnect();

	/** Read available data and broadcast it. 读取可用数据并广播。 */
	void PollReceive();

	/** Send queued data. 发送队列中的数据。 */
	bool FlushSend();

	/** Release the socket and stop polling. 释放 Socket 并停止轮询。 */
	void ReleaseSocket();

	/** Connection lost: release, then broadcast On TCP Disconnected. 连接丢失：先释放再广播断开事件。 */
	void HandleConnectionLost(const FString& Reason);

	/** Connect failed: release, then broadcast On TCP Error. 连接失败：先释放再广播错误事件。 */
	void HandleConnectFailed(const FString& Reason);

	/** Store and broadcast the error. 记录并广播错误。 */
	void ReportError(const FString& InError);

	/** Connected socket. 已创建的 Socket。 */
	FSocket* Socket = nullptr;

	/** Polling timer, active only while connecting or connected. 轮询定时器，仅在连接中 / 已连接时运行。 */
	FTimerHandle PollTimer;

	/** Incremented on each connect / release, used to drop stale callbacks. 每次连接 / 释放递增，用于丢弃过期回调。 */
	uint32 ConnectionSerial = 0;

	/** Receive settings. 接收设置。 */
	EUDPDataFormat ReceiveFormat = EUDPDataFormat::UTF8;
	ETCPMessageFraming ReceiveFraming = ETCPMessageFraming::None;

	/** Connect timeout bookkeeping. 连接超时记录。 */
	double ConnectStartTime = 0.0;
	float ConnectTimeoutSeconds = 5.0f;
	int32 ConnectPollCount = 0;

	/** Target description used in messages. 用于提示信息的目标描述。 */
	FString TargetDescription;

	/** Last connection target and auto-reconnect state. 最近连接目标与自动重连状态。 */
	FString LastHost;
	int32 LastPort = 0;
	bool bAutoReconnectEnabled = false;
	float AutoReconnectInterval = 3.0f;
	int32 AutoReconnectMaxAttempts = 0;
	int32 CurrentReconnectAttempt = 0;
	FTimerHandle ReconnectTimerHandle;

	/** Reused read buffer, allocated only while connected. 复用的读缓冲区，仅连接期间分配。 */
	TArray<uint8> ReadBuffer;

	/** Partial line kept between reads (New Line framing). 按行拆分时跨次读取保留的半行数据。 */
	TArray<uint8> LineBuffer;

	/** Bytes waiting to be sent. 待发送的数据。 */
	TArray<uint8> SendQueue;

	/** Last error message. 最近一次错误信息。 */
	FString LastError;
};
