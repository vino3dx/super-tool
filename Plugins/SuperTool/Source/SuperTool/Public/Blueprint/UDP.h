#pragma once

#include "CoreMinimal.h"
#include "Core/SuperToolCoreTypes.h"
#include "SuperToolActor.h"
#include "Sockets.h"
#include "UDP.generated.h"

/**
 * UDP payload data format.
 * UDP 数据格式。
 */
UENUM(BlueprintType)
enum class EUDPDataFormat : uint8
{
	/** UTF-8 encoded text. / UTF-8 编码文本。 */
	UTF8  UMETA(DisplayName = "UTF-8 String"),
	/** ANSI encoded text. / ANSI 编码文本。 */
	ANSI  UMETA(DisplayName = "ANSI String"),
	/** ASCII encoded text. / ASCII 编码文本。 */
	ASCII UMETA(DisplayName = "ASCII String"),
	/** Hex text, e.g. '01 0A FF' or '010AFF'. / 十六进制文本，例如 '01 0A FF' 或 '010AFF'。 */
	HEX   UMETA(DisplayName = "Hex String")
};

// Keep the legacy Blueprint enum numerically compatible with the shared Core
// contract so adapters can convert without changing existing nodes.
static_assert(static_cast<uint8>(EUDPDataFormat::UTF8) == static_cast<uint8>(ESuperToolDataFormat::UTF8), "EUDPDataFormat/ESuperToolDataFormat mismatch");
static_assert(static_cast<uint8>(EUDPDataFormat::ANSI) == static_cast<uint8>(ESuperToolDataFormat::ANSI), "EUDPDataFormat/ESuperToolDataFormat mismatch");
static_assert(static_cast<uint8>(EUDPDataFormat::ASCII) == static_cast<uint8>(ESuperToolDataFormat::ASCII), "EUDPDataFormat/ESuperToolDataFormat mismatch");
static_assert(static_cast<uint8>(EUDPDataFormat::HEX) == static_cast<uint8>(ESuperToolDataFormat::HEX), "EUDPDataFormat/ESuperToolDataFormat mismatch");

/**
 * Result of a UDP receive attempt.
 * UDP 接收结果。
 */
UENUM(BlueprintType)
enum class EUDPReceiveResult : uint8
{
	/** A datagram was received. / 成功接收到一个数据报。 */
	Data   UMETA(DisplayName = "Data", ToolTip = "A datagram was received. / 成功接收到一个数据报。"),
	/** No datagram is available right now; this is not an error. / 当前没有可读取的数据，不是错误。 */
	NoData UMETA(DisplayName = "No Data", ToolTip = "No datagram is available right now; this is not an error. / 当前没有可读取的数据，不是错误。"),
	/** A socket error occurred. / 发生真实的 Socket 错误。 */
	Error  UMETA(DisplayName = "Error", ToolTip = "A socket error occurred. / 发生真实的 Socket 错误。")
};

/**
 * Fired when a datagram is received in event mode.
 * 事件模式下收到数据报时触发。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUDPDataReceivedSignature, const FString&, Message, const FString&, SenderIP, int32, SenderPort);

/**
 * Fired when a UDP error occurs.
 * UDP 发生错误时触发。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUDPErrorSignature, const FString&, ErrorMessage);

/**
 * UDP communication actor with polling and event-driven receive modes.
 * UDP 通信 Actor，支持轮询与事件两种接收模式。
 * 继承关系：AUDP -> ASuperToolActor -> AActor。
 * Inheritance: AUDP -> ASuperToolActor -> AActor.
 */
UCLASS(Blueprintable, meta = (DisplayName = "SuperTool UDP"))
class SUPERTOOL_API AUDP : public ASuperToolActor
{
	GENERATED_BODY()

public:
	AUDP();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void BeginDestroy() override;

public:
	/**
	 * Whether the receiver socket is bound and listening.
	 * 接收 Socket 是否已绑定并在监听。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SuperTool|UDP")
	bool bIsListening = false;

	/**
	 * Whether event-driven receive mode is active.
	 * 是否处于事件驱动接收模式。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SuperTool|UDP")
	bool bIsEventMode = false;

	/** Receive socket. 接收 Socket。 */
	FSocket* ListenSocket = nullptr;

	/**
	 * Start receiving UDP datagrams in polling mode.
	 * 启动 UDP 接收（轮询模式），需要蓝图主动调用 Receive UDP 或 Receive UDP Ex 读取数据。
	 *
	 * @param SocketName Debug name of the socket. Socket 调试名称。
	 * @param ListenPort Local port to bind, 0 lets the system choose. 本地监听端口，0 表示由系统分配。
	 * @return True if the socket was created and bound. Socket 创建并绑定成功返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|UDP", meta = (DisplayName = "Start UDP Receiver"))
	bool StartUDPReceiver(const FString& SocketName, int32 ListenPort);

	/**
	 * Start receiving UDP datagrams with Blueprint events.
	 * 启动 UDP 接收并启用事件模式：Actor 内部轮询 Socket，并把数据通过事件通知蓝图。
	 *
	 * @param SocketName Debug name of the socket. Socket 调试名称。
	 * @param ListenPort Local port to bind, 0 lets the system choose. 本地监听端口，0 表示由系统分配。
	 * @param DataFormat Format used to decode received data. 接收数据的解码格式。
	 * @return True if the socket was created, bound and event polling started. 成功返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|UDP", meta = (DisplayName = "Start UDP Receiver With Events"))
	bool StartUDPReceiverWithEvents(const FString& SocketName, int32 ListenPort, EUDPDataFormat DataFormat = EUDPDataFormat::UTF8);

	/**
	 * Stop receiving and release the receiver socket, including event polling.
	 * 停止接收并释放接收 Socket，同时停止事件轮询。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|UDP", meta = (DisplayName = "Stop UDP Receiver"))
	void StopUDPReceiver();

	/**
	 * Receive one datagram and convert it to a string (polling mode).
	 * 接收一个数据报并转换为字符串（轮询模式）。
	 *
	 * @param DataFormat Format used to decode the datagram. 数据解码格式。
	 * @param OutString Received text; empty when no data. 接收到的文本，无数据时为空。
	 * @return True when a datagram was received. 收到数据返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|UDP", meta = (DisplayName = "Receive UDP"))
	bool ReceiveUDP(EUDPDataFormat DataFormat, FString& OutString);

	/**
	 * Receive one datagram with sender information and explicit result (polling mode).
	 * 接收一个数据报，返回结果状态、发送方 IP 与端口（轮询模式）。
	 *
	 * @param DataFormat Format used to decode the datagram. 数据解码格式。
	 * @param OutMessage Received text. 接收到的文本。
	 * @param OutSenderIP IP address of the sender. 发送方 IP。
	 * @param OutSenderPort Port of the sender. 发送方端口。
	 * @return Data / No Data / Error. 结果状态：有数据 / 无数据 / 错误。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|UDP", meta = (DisplayName = "Receive UDP Ex"))
	EUDPReceiveResult ReceiveUDPEx(EUDPDataFormat DataFormat, FString& OutMessage, FString& OutSenderIP, int32& OutSenderPort);

	/**
	 * Send a string as a UDP datagram. Broadcast addresses are supported.
	 * 发送字符串数据报，支持广播地址。
	 *
	 * @param Message Text to send. 要发送的文本。
	 * @param TargetIP Target IPv4 address. 目标 IPv4 地址。
	 * @param TargetPort Target port, range 1-65535. 目标端口，范围 1-65535。
	 * @param DataFormat Encoding used for the payload. 负载编码格式。
	 * @return True when the datagram was sent completely. 数据完整发送返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|UDP", meta = (DisplayName = "Send UDP"))
	bool SendUDP(const FString& Message, const FString& TargetIP, int32 TargetPort, EUDPDataFormat DataFormat);

	/**
	 * Get the actual bound local port.
	 * 获取实际绑定的本地端口。
	 *
	 * @return Actual bound port, or 0 when not listening. 实际绑定端口，未监听时返回 0。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|UDP", meta = (DisplayName = "Get Local UDP Port"))
	int32 GetLocalUDPPort() const;

	/**
	 * Get the last UDP error message.
	 * 获取最近一次 UDP 错误信息，成功操作后会自动清除。
	 *
	 * @return Last error message; empty when there is no pending error. 最近一次错误信息，无错误时为空。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|UDP", meta = (DisplayName = "Get Last UDP Error"))
	FString GetLastUDPError() const;

	/**
	 * Fired when a datagram is received in event mode.
	 * 事件模式下收到数据报时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|UDP")
	FUDPDataReceivedSignature OnUDPDataReceived;

	/**
	 * Fired when a UDP error occurs.
	 * UDP 发生错误时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|UDP")
	FUDPErrorSignature OnUDPError;

private:
	/** Receive one datagram and report its status. 读取一个数据报并返回状态。 */
	EUDPReceiveResult ReceiveRaw(TArray<uint8>& OutData, FString& OutSenderIP, int32& OutSenderPort, FString& OutError, int32& OutErrorCode);

	/** Convert bytes to a string. 字节转字符串。 */
	FString BytesToString(const TArray<uint8>& Data, EUDPDataFormat Format) const;

	/** Convert a string to bytes, with an explicit error message. 字符串转字节，并输出错误原因。 */
	bool StringToBytes(const FString& InString, EUDPDataFormat Format, TArray<uint8>& OutData, FString& OutError) const;

	/** Timer callback used by event mode. 事件模式的定时器回调。 */
	void PollEvents();

	/** Lazily create and reuse the send socket. 懒创建并复用发送 Socket。 */
	FSocket* GetOrCreateSendSocket();

	/** Close and release the receiver socket. 关闭并释放接收 Socket。 */
	void ReleaseListenSocket();

	/** Close and release the sender socket. 关闭并释放发送 Socket。 */
	void ReleaseSendSocket();

	/** Store the error and optionally broadcast it. 记录错误并按需广播。 */
	void ReportError(const FString& InError, bool bFatal, bool bForceBroadcast = false);

	/** Clear the pending error at the start of an operation. 操作开始时清除当前错误。 */
	void ClearLastError();

	/** Clear the pending error and the broadcast dedupe state after a successful operation. 成功操作后清除错误与广播去重状态。 */
	void ResetErrorState();

	/** Whether the socket error is recoverable. 判断 Socket 错误是否可恢复。 */
	static bool IsRecoverableSocketError(int32 ErrorCode);

	/** Sender socket, reused across Send UDP calls. 发送 Socket，在多次发送之间复用。 */
	FSocket* SendSocket = nullptr;

	/** Reused receive buffer. 复用的接收缓冲区。 */
	TArray<uint8> ReceiveBuffer;

	/** Cached sender address used by RecvFrom. 用于 RecvFrom 的发送方地址缓存。 */
	TSharedPtr<FInternetAddr> SenderAddress;

	/** Event polling timer. 事件轮询定时器。 */
	FTimerHandle EventPollTimer;

	/** Last error message. 最近一次错误信息。 */
	FString LastError;

	/** Last error message broadcast to Blueprint, used to avoid spam. 最近一次广播的错误，避免刷屏。 */
	FString LastBroadcastError;

	/** Format used by event mode. 事件模式使用的解码格式。 */
	EUDPDataFormat EventDataFormat = EUDPDataFormat::UTF8;
};
