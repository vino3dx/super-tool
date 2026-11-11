#include "UDP.h"
#include "SocketSubsystem.h"
#include "Common/UdpSocketBuilder.h"
#include "Engine/World.h"
#include "TimerManager.h"

/** Maximum UDP payload size in bytes. UDP 最大有效负载（字节）。 */
static constexpr int32 MaxUDPPayloadSize = 65507;

/** Maximum datagrams handled per event-mode tick, prevents GameThread stalls. 每帧事件模式最多处理的数据报数量。 */
static constexpr int32 MaxDatagramsPerEventTick = 32;

/**
 * 严格解析 HEX 字符串，支持 "01 0A FF" 与 "010AFF"。
 * Strictly parse a HEX string. Accepts "01 0A FF" and "010AFF".
 */
static bool ParseHexString(const FString& InString, TArray<uint8>& OutData, FString& OutError)
{
	OutData.Reset();
	OutError.Reset();

	TArray<TCHAR> Digits;
	Digits.Reserve(InString.Len());

	for (int32 Index = 0; Index < InString.Len(); ++Index)
	{
		const TCHAR Char = InString[Index];

		if (FChar::IsWhitespace(Char))
		{
			continue;
		}

		Digits.Add(Char);
	}

	if (Digits.Num() == 0)
	{
		// 空串或纯空白视为零字节负载，与 4.5.1 行为一致
		return true;
	}

	if ((Digits.Num() % 2) != 0)
	{
		OutError = FString::Printf(TEXT("HEX 位数必须为偶数，当前为 %d / HEX string must contain an even number of digits (got %d)."), Digits.Num(), Digits.Num());
		return false;
	}

	auto HexValue = [](TCHAR Char, uint8& OutValue) -> bool
	{
		if (Char >= '0' && Char <= '9')
		{
			OutValue = static_cast<uint8>(Char - '0');
			return true;
		}

		if (Char >= 'a' && Char <= 'f')
		{
			OutValue = static_cast<uint8>(Char - 'a' + 10);
			return true;
		}

		if (Char >= 'A' && Char <= 'F')
		{
			OutValue = static_cast<uint8>(Char - 'A' + 10);
			return true;
		}

		return false;
	};

	OutData.Reserve(Digits.Num() / 2);

	for (int32 Index = 0; Index < Digits.Num(); Index += 2)
	{
		uint8 High = 0;
		uint8 Low = 0;

		if (!HexValue(Digits[Index], High))
		{
			OutError = FString::Printf(TEXT("非法 HEX 字符 '%c'（第 %d 位）/ Invalid HEX character '%c' at digit %d."), Digits[Index], Index + 1, Digits[Index], Index + 1);
			OutData.Reset();
			return false;
		}

		if (!HexValue(Digits[Index + 1], Low))
		{
			OutError = FString::Printf(TEXT("非法 HEX 字符 '%c'（第 %d 位）/ Invalid HEX character '%c' at digit %d."), Digits[Index + 1], Index + 2, Digits[Index + 1], Index + 2);
			OutData.Reset();
			return false;
		}

		OutData.Add(static_cast<uint8>((High << 4) | Low));
	}

	return true;
}

AUDP::AUDP()
{
	// 禁用 Tick，提高性能
	PrimaryActorTick.bCanEverTick = false;
}

void AUDP::BeginPlay()
{
	Super::BeginPlay();
}

void AUDP::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 结束时停止事件轮询并释放接收 Socket
	StopUDPReceiver();

	// 释放发送 Socket
	ReleaseSendSocket();

	Super::EndPlay(EndPlayReason);
}

void AUDP::BeginDestroy()
{
	// BeginDestroy 阶段不依赖 World / TimerManager，只做幂等的 Socket 释放
	ReleaseListenSocket();
	ReleaseSendSocket();

	Super::BeginDestroy();
}

/* ================= 资源释放 ================= */

void AUDP::ReleaseListenSocket()
{
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);

	if (ListenSocket)
	{
		if (SS)
		{
			ListenSocket->Close();
			SS->DestroySocket(ListenSocket);
		}

		ListenSocket = nullptr;
	}

	SenderAddress.Reset();
	ReceiveBuffer.Empty();
	bIsListening = false;
	bIsEventMode = false;
}

void AUDP::ReleaseSendSocket()
{
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);

	if (SendSocket)
	{
		if (SS)
		{
			SendSocket->Close();
			SS->DestroySocket(SendSocket);
		}

		SendSocket = nullptr;
	}
}

/* ================= 错误处理 ================= */

void AUDP::ClearLastError()
{
	LastError.Empty();
}

void AUDP::ResetErrorState()
{
	LastError.Empty();
	LastBroadcastError.Empty();
}

bool AUDP::IsRecoverableSocketError(int32 ErrorCode)
{
	switch (static_cast<ESocketErrors>(ErrorCode))
	{
	case SE_NO_ERROR:
	case SE_EWOULDBLOCK:
	case SE_EINTR:
	case SE_ECONNRESET:
	case SE_ENOBUFS:
		return true;

	default:
		return false;
	}
}

void AUDP::ReportError(const FString& InError, bool bFatal, bool bForceBroadcast)
{
	if (!InError.IsEmpty())
	{
		LastError = InError;
	}

	// 相同错误只广播一次，避免事件刷屏；致命错误强制广播
	if (bForceBroadcast || InError != LastBroadcastError)
	{
		LastBroadcastError = InError;
		OnUDPError.Broadcast(InError);
	}

	// 致命错误：停止监听，并正确更新 bIsListening / Socket / 定时器状态
	if (bFatal)
	{
		StopUDPReceiver();
	}
}

/* ================= 接收器 ================= */

bool AUDP::StartUDPReceiver(const FString& SocketName, int32 ListenPort)
{
	// 重复启动时先关闭旧 Socket / 停止旧事件轮询
	StopUDPReceiver();
	ClearLastError();

	if (ListenPort < 0 || ListenPort > 65535)
	{
		ReportError(FString::Printf(TEXT("监听端口超出范围（%d），有效范围 0-65535 / Invalid listen port %d."), ListenPort, ListenPort), false);
		return false;
	}

	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS)
	{
		ReportError(TEXT("Socket 子系统不可用 / Socket subsystem is not available."), false);
		return false;
	}

	// 绑定到指定端口
	const FIPv4Endpoint Endpoint(FIPv4Address::Any, ListenPort);

	// 创建 UDP Socket
	ListenSocket = FUdpSocketBuilder(*SocketName)
		.AsNonBlocking() // 非阻塞
		.AsReusable() // 可复用
		.BoundToEndpoint(Endpoint) // 绑定端口
		.WithReceiveBufferSize(2 * 1024 * 1024); // 接收缓冲区大小

	if (!ListenSocket)
	{
		ReportError(FString::Printf(TEXT("创建 UDP 接收 Socket 失败，端口 %d 可能已被占用 / Failed to bind UDP receive socket on port %d."), ListenPort, ListenPort), false);
		return false;
	}

	SenderAddress = SS->CreateInternetAddr();
	ReceiveBuffer.SetNumUninitialized(MaxUDPPayloadSize);

	bIsListening = true;
	bIsEventMode = false;

	ResetErrorState();
	return true;
}

bool AUDP::StartUDPReceiverWithEvents(const FString& SocketName, int32 ListenPort, EUDPDataFormat DataFormat)
{
	// 复用轮询模式的 Socket 创建与绑定逻辑
	if (!StartUDPReceiver(SocketName, ListenPort))
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		ReportError(TEXT("World 不可用，无法启动事件轮询 / World is not available; cannot start event polling."), true);
		return false;
	}

	bIsEventMode = true;
	EventDataFormat = DataFormat;

	// 使用明确大于零的间隔轮询，避免依赖 Actor Tick
	World->GetTimerManager().SetTimer(EventPollTimer, this, &AUDP::PollEvents, 0.01f, true);

	return true;
}

void AUDP::StopUDPReceiver()
{
	bIsEventMode = false;

	// 优先在 EndPlay / 正常流程中清理定时器
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EventPollTimer);
	}

	EventPollTimer.Invalidate();

	ReleaseListenSocket();
}

int32 AUDP::GetLocalUDPPort() const
{
	// 返回 getsockname 查询到的真实绑定端口，未监听时返回 0
	return ListenSocket ? ListenSocket->GetPortNo() : 0;
}

FString AUDP::GetLastUDPError() const
{
	return LastError;
}

/* ================= 接收实现 ================= */

EUDPReceiveResult AUDP::ReceiveRaw(
	TArray<uint8>& OutData,
	FString& OutSenderIP,
	int32& OutSenderPort,
	FString& OutError,
	int32& OutErrorCode)
{
	OutData.Reset();
	OutSenderIP.Empty();
	OutSenderPort = 0;
	OutError.Empty();
	OutErrorCode = static_cast<int32>(SE_NO_ERROR);

	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!ListenSocket || !SS)
	{
		OutError = TEXT("UDP 接收 Socket 未初始化，请先调用 Start UDP Receiver / UDP receive socket is not initialized.");
		return EUDPReceiveResult::Error;
	}

	if (!SenderAddress.IsValid())
	{
		SenderAddress = SS->CreateInternetAddr();
	}

	if (!SenderAddress.IsValid())
	{
		OutError = TEXT("无法创建发送方地址对象 / Failed to create sender address.");
		return EUDPReceiveResult::Error;
	}

	if (ReceiveBuffer.Num() != MaxUDPPayloadSize)
	{
		ReceiveBuffer.SetNumUninitialized(MaxUDPPayloadSize);
	}

	int32 BytesRead = 0;
	const bool bReceived = ListenSocket->RecvFrom(
		ReceiveBuffer.GetData(),
		ReceiveBuffer.Num(),
		BytesRead,
		*SenderAddress);

	if (bReceived)
	{
		if (BytesRead > 0)
		{
			OutData.SetNumUninitialized(BytesRead);
			FMemory::Memcpy(OutData.GetData(), ReceiveBuffer.GetData(), BytesRead);

			OutSenderIP = SenderAddress->ToString(false);
			OutSenderPort = SenderAddress->GetPort();

			// 成功收到数据才清除旧错误
			ResetErrorState();
			return EUDPReceiveResult::Data;
		}

		// 零长度数据报：与 4.5.1 一致视为无数据，且不读取可能过期的错误码
		return EUDPReceiveResult::NoData;
	}

	const ESocketErrors SocketError = SS->GetLastErrorCode();
	OutErrorCode = static_cast<int32>(SocketError);

	// 非阻塞 Socket 的正常无数据状态
	if (SocketError == SE_EWOULDBLOCK || SocketError == SE_NO_ERROR)
	{
		return EUDPReceiveResult::NoData;
	}

	OutError = FString::Printf(
		TEXT("UDP 接收错误（代码 %d）：%s / UDP receive error (code %d): %s"),
		OutErrorCode,
		SS->GetSocketError(SocketError),
		OutErrorCode,
		SS->GetSocketError(SocketError));

	return EUDPReceiveResult::Error;
}

bool AUDP::ReceiveUDP(EUDPDataFormat DataFormat, FString& OutString)
{
	OutString.Empty();

	if (bIsEventMode)
	{
		ReportError(TEXT("事件模式已启用，请通过 On UDP Data Received 接收数据，或先停止事件模式 / Event mode is active; use On UDP Data Received or stop event mode first."), false);
		return false;
	}

	TArray<uint8> RawData;
	FString SenderIP;
	int32 SenderPort = 0;
	FString Error;
	int32 ErrorCode = static_cast<int32>(SE_NO_ERROR);

	const EUDPReceiveResult Result = ReceiveRaw(RawData, SenderIP, SenderPort, Error, ErrorCode);

	if (Result == EUDPReceiveResult::Data)
	{
		OutString = BytesToString(RawData, DataFormat);
		return true;
	}

	if (Result == EUDPReceiveResult::Error)
	{
		const bool bFatal = !IsRecoverableSocketError(ErrorCode);
		ReportError(Error, bFatal, bFatal);
	}

	return false;
}

EUDPReceiveResult AUDP::ReceiveUDPEx(
	EUDPDataFormat DataFormat,
	FString& OutMessage,
	FString& OutSenderIP,
	int32& OutSenderPort)
{
	OutMessage.Empty();
	OutSenderIP.Empty();
	OutSenderPort = 0;

	if (bIsEventMode)
	{
		ReportError(TEXT("事件模式已启用，请通过 On UDP Data Received 接收数据，或先停止事件模式 / Event mode is active; use On UDP Data Received or stop event mode first."), false);
		return EUDPReceiveResult::Error;
	}

	TArray<uint8> RawData;
	FString Error;
	int32 ErrorCode = static_cast<int32>(SE_NO_ERROR);

	const EUDPReceiveResult Result = ReceiveRaw(RawData, OutSenderIP, OutSenderPort, Error, ErrorCode);

	if (Result == EUDPReceiveResult::Data)
	{
		OutMessage = BytesToString(RawData, DataFormat);
		return EUDPReceiveResult::Data;
	}

	if (Result == EUDPReceiveResult::Error)
	{
		const bool bFatal = !IsRecoverableSocketError(ErrorCode);
		ReportError(Error, bFatal, bFatal);
	}

	return Result;
}

void AUDP::PollEvents()
{
	if (!bIsEventMode || !ListenSocket)
	{
		return;
	}

	for (int32 Index = 0; Index < MaxDatagramsPerEventTick; ++Index)
	{
		// 事件回调中可能调用 Stop UDP Receiver，及时退出
		if (!bIsEventMode || !ListenSocket)
		{
			return;
		}

		TArray<uint8> RawData;
		FString SenderIP;
		int32 SenderPort = 0;
		FString Error;
		int32 ErrorCode = static_cast<int32>(SE_NO_ERROR);

		const EUDPReceiveResult Result = ReceiveRaw(RawData, SenderIP, SenderPort, Error, ErrorCode);

		if (Result == EUDPReceiveResult::NoData)
		{
			return;
		}

		if (Result == EUDPReceiveResult::Error)
		{
			const bool bFatal = !IsRecoverableSocketError(ErrorCode);
			ReportError(Error, bFatal, bFatal);
			return;
		}

		const FString Message = BytesToString(RawData, EventDataFormat);
		OnUDPDataReceived.Broadcast(Message, SenderIP, SenderPort);
	}
}

/* ================= 发送实现 ================= */

FSocket* AUDP::GetOrCreateSendSocket()
{
	if (SendSocket)
	{
		return SendSocket;
	}

	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS)
	{
		ReportError(TEXT("Socket 子系统不可用 / Socket subsystem is not available."), false);
		return nullptr;
	}

	// 发送 Socket 与接收 Socket 生命周期独立：懒创建、复用、在 EndPlay / 销毁时释放
	SendSocket = FUdpSocketBuilder(TEXT("SuperTool_UDP_Send"))
		.AsNonBlocking()
		.AsReusable()
		.WithBroadcast()
		.WithSendBufferSize(2 * 1024 * 1024);

	if (!SendSocket)
	{
		ReportError(TEXT("创建 UDP 发送 Socket 失败 / Failed to create UDP send socket."), false);
	}

	return SendSocket;
}

bool AUDP::SendUDP(
	const FString& Message,
	const FString& TargetIP,
	int32 TargetPort,
	EUDPDataFormat DataFormat)
{
	ClearLastError();

	if (TargetPort < 1 || TargetPort > 65535)
	{
		ReportError(FString::Printf(TEXT("目标端口超出范围（%d），有效范围 1-65535 / Invalid target port %d."), TargetPort, TargetPort), false);
		return false;
	}

	// 解析目标 IP
	FIPv4Address Addr;
	if (!FIPv4Address::Parse(TargetIP, Addr))
	{
		ReportError(FString::Printf(TEXT("无法解析目标 IP：%s / Invalid target IP: %s"), *TargetIP, *TargetIP), false);
		return false;
	}

	// 字符串转字节数组
	TArray<uint8> Payload;
	FString ConvertError;
	if (!StringToBytes(Message, DataFormat, Payload, ConvertError))
	{
		ReportError(ConvertError, false);
		return false;
	}

	// 允许零长度数据报，保持与 4.5.1 一致的行为
	if (Payload.Num() > MaxUDPPayloadSize)
	{
		ReportError(FString::Printf(TEXT("UDP 负载过大（%d 字节），最大 %d 字节 / UDP payload too large (%d bytes, max %d)."), Payload.Num(), MaxUDPPayloadSize, Payload.Num(), MaxUDPPayloadSize), false);
		return false;
	}

	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS)
	{
		ReportError(TEXT("Socket 子系统不可用 / Socket subsystem is not available."), false);
		return false;
	}

	FSocket* Socket = GetOrCreateSendSocket();
	if (!Socket)
	{
		return false;
	}

	TSharedRef<FInternetAddr> Dest = SS->CreateInternetAddr();
	Dest->SetIp(Addr.Value);
	Dest->SetPort(TargetPort);

	int32 BytesSent = 0;
	const bool bOK = Socket->SendTo(Payload.GetData(), Payload.Num(), BytesSent, *Dest);

	if (!bOK)
	{
		const ESocketErrors SocketError = SS->GetLastErrorCode();
		const FString Error = FString::Printf(
			TEXT("UDP 发送失败（代码 %d）：%s / UDP send failed (code %d): %s"),
			static_cast<int32>(SocketError),
			SS->GetSocketError(SocketError),
			static_cast<int32>(SocketError),
			SS->GetSocketError(SocketError));

		ReportError(Error, false);

		// 致命 Socket 错误只重建发送 Socket，不影响接收端
		if (!IsRecoverableSocketError(static_cast<int32>(SocketError)))
		{
			ReleaseSendSocket();
		}

		return false;
	}

	if (BytesSent != Payload.Num())
	{
		ReportError(FString::Printf(TEXT("UDP 数据未完整发送（%d/%d 字节）/ UDP datagram not fully sent (%d/%d bytes)."), BytesSent, Payload.Num(), BytesSent, Payload.Num()), false);
		return false;
	}

	ResetErrorState();
	return true;
}

/* ================= 数据转换 ================= */

FString AUDP::BytesToString(
	const TArray<uint8>& Data,
	EUDPDataFormat Format) const
{
	switch (Format)
	{
	case EUDPDataFormat::UTF8:
	{
		// UTF8 转 FString
		FUTF8ToTCHAR Convert(
			reinterpret_cast<const ANSICHAR*>(Data.GetData()),
			Data.Num());

		return FString(Convert.Length(), Convert.Get());
	}

	case EUDPDataFormat::ANSI:
	case EUDPDataFormat::ASCII:
	{
		// ANSI/ASCII 转 FString
		return FString(
			StringCast<TCHAR>(
				reinterpret_cast<const ANSICHAR*>(Data.GetData()),
				Data.Num()).Get());
	}

	case EUDPDataFormat::HEX:
	{
		// 转十六进制字符串
		FString Hex;
		for (uint8 B : Data)
		{
			Hex += FString::Printf(TEXT("%02X "), B);
		}
		return Hex.TrimEnd();
	}
	}

	return TEXT("");
}

bool AUDP::StringToBytes(
	const FString& InString,
	EUDPDataFormat Format,
	TArray<uint8>& OutData,
	FString& OutError) const
{
	OutError.Reset();

	switch (Format)
	{
	case EUDPDataFormat::UTF8:
	{
		// FString 转 UTF8
		FTCHARToUTF8 Conv(*InString);
		OutData.Append(
			reinterpret_cast<const uint8*>(Conv.Get()),
			Conv.Length());
		return true;
	}

	case EUDPDataFormat::ANSI:
	case EUDPDataFormat::ASCII:
	{
		// FString 转 ANSI/ASCII
		auto Converted = StringCast<ANSICHAR>(*InString);
		OutData.Append(
			reinterpret_cast<const uint8*>(Converted.Get()),
			Converted.Length());
		return true;
	}

	case EUDPDataFormat::HEX:
	{
		// 支持 "01 0A FF" 与 "010AFF"，非法输入返回明确错误
		return ParseHexString(InString, OutData, OutError);
	}
	}

	OutError = TEXT("未知的数据格式 / Unknown data format.");
	return false;
}
