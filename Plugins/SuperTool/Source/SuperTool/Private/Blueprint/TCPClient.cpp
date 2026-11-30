#include "TCPClient.h"
#include "SuperToolCompat.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "Interfaces/IPv4/IPv4Address.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Async/Async.h"
#include "Core/SuperToolDataFormat.h"

namespace

{
	inline void RemoveLeadingBytesNoShrink(TArray<uint8>& Buffer, int32 Count)
	{
		SuperToolCompat::RemoveLeadingNoShrink(Buffer, Count);
	}
}

/** Poll interval in seconds while connecting / connected. 连接中 / 已连接时的轮询间隔（秒）。 */
static constexpr float TCPPollInterval = 0.01f;

/** Read buffer size. 单次读取缓冲区大小。 */
static constexpr int32 TCPReadChunkSize = 64 * 1024;

/** Maximum reads per poll, prevents GameThread stalls (1 MB per poll). 每次轮询最多读取次数，避免卡住游戏线程。 */
static constexpr int32 TCPMaxReadsPerPoll = 16;

/** Maximum bytes kept for an unfinished line. 未完成行的最大缓存字节数。 */
static constexpr int32 TCPMaxLineBytes = 1024 * 1024;

/** Maximum bytes waiting in the send queue. 发送队列最大字节数。 */
static constexpr int32 TCPMaxSendQueueBytes = 8 * 1024 * 1024;

/** Error state is checked every N connect polls (the check itself may cost ~2 ms). 每 N 次连接轮询检查一次错误状态。 */
static constexpr int32 TCPConnectErrorCheckInterval = 10;

ATCPClient::ATCPClient()
{
	// 使用按需启动的定时器轮询，不需要 Tick
	PrimaryActorTick.bCanEverTick = false;
}

void ATCPClient::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelReconnectTimer();
	ReleaseSocket();

	Super::EndPlay(EndPlayReason);
}

void ATCPClient::BeginDestroy()
{
	// 兜底释放（幂等）：此阶段不访问 World / TimerManager
	if (Socket)
	{
		if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
		{
			Socket->Close();
			SS->DestroySocket(Socket);
		}
		Socket = nullptr;
	}

	Super::BeginDestroy();
}

/* ================= 连接 ================= */

bool ATCPClient::ConnectTCP(const FString& Host, int32 Port, EUDPDataFormat DataFormat, ETCPMessageFraming Framing, float ConnectTimeout)
{
	return ConnectInternal(Host, Port, DataFormat, Framing, ConnectTimeout, true);
}

bool ATCPClient::ConnectInternal(const FString& Host, int32 Port, EUDPDataFormat DataFormat, ETCPMessageFraming Framing, float ConnectTimeout, bool bResetRetryCount)
{
	// 重复连接时先取消挂起重连并关闭旧连接
	CancelReconnectTimer();
	ReleaseSocket();
	LastError.Empty();

	if (bResetRetryCount)
	{
		CurrentReconnectAttempt = 0;
	}

	const FString TrimmedHost = Host.TrimStartAndEnd();

	if (TrimmedHost.IsEmpty())
	{
		ReportError(TEXT("TCP 服务器地址为空 / TCP host is empty."));
		return false;
	}

	if (Port < 1 || Port > 65535)
	{
		ReportError(FString::Printf(TEXT("TCP 端口超出范围（%d），有效范围 1-65535 / Invalid TCP port %d."), Port, Port));
		return false;
	}

	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS)
	{
		ReportError(TEXT("Socket 子系统不可用 / Socket subsystem is not available."));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		ReportError(TEXT("World 不可用，无法连接 / World is not available; cannot connect."));
		return false;
	}

	LastHost = TrimmedHost;
	LastPort = Port;
	ReceiveFormat = DataFormat;
	ReceiveFraming = Framing;
	ConnectTimeoutSeconds = ConnectTimeout > 0.0f ? ConnectTimeout : 5.0f;
	ConnectStartTime = FPlatformTime::Seconds();
	ConnectPollCount = 0;
	TargetDescription = FString::Printf(TEXT("%s:%d"), *TrimmedHost, Port);

	bIsConnecting = true;
	const uint32 Serial = ++ConnectionSerial;

	// 定时器同时负责连接超时检查，连接结束或释放时停止
	World->GetTimerManager().SetTimer(PollTimer, this, &ATCPClient::Poll, TCPPollInterval, true);

	// IPv4 地址直接连接
	FIPv4Address IPv4;
	if (FIPv4Address::Parse(TrimmedHost, IPv4))
	{
		TSharedRef<FInternetAddr> Address = SS->CreateInternetAddr();
		Address->SetIp(IPv4.Value);
		Address->SetPort(Port);
		BeginSocketConnect(Address);
		return bIsConnecting;
	}

	// 域名：异步解析，避免阻塞游戏线程
	TWeakObjectPtr<ATCPClient> WeakThis(this);
	SS->GetAddressInfoAsync([WeakThis, Serial, Port](FAddressInfoResult Result)
	{
		AsyncTask(ENamedThreads::GameThread, [WeakThis, Serial, Port, Result]()
		{
			ATCPClient* Self = WeakThis.Get();
			if (!Self || Self->ConnectionSerial != Serial || !Self->bIsConnecting || Self->Socket)
			{
				// 已断开、已重连或已超时，丢弃过期结果
				return;
			}

			if (Result.ReturnCode != SE_NO_ERROR || Result.Results.Num() == 0)
			{
				Self->HandleConnectFailed(FString::Printf(
					TEXT("无法解析主机 %s / Failed to resolve host %s."),
					*Self->TargetDescription, *Self->TargetDescription));
				return;
			}

			TSharedRef<FInternetAddr> Address = Result.Results[0].Address;
			Address->SetPort(Port);
			Self->BeginSocketConnect(Address);
		});
	}, *TrimmedHost, nullptr, EAddressInfoFlags::Default, FNetworkProtocolTypes::IPv4);

	return true;
}

void ATCPClient::BeginSocketConnect(const TSharedRef<FInternetAddr>& Address)
{
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS)
	{
		HandleConnectFailed(TEXT("Socket 子系统不可用 / Socket subsystem is not available."));
		return;
	}

	Socket = SS->CreateSocket(NAME_Stream, TEXT("SuperTool_TCP_Client"), Address->GetProtocolType());
	if (!Socket)
	{
		HandleConnectFailed(TEXT("创建 TCP Socket 失败 / Failed to create TCP socket."));
		return;
	}

	Socket->SetNonBlocking(true);
	// 关闭 Nagle，降低小消息延迟
	Socket->SetNoDelay(true);

	// 非阻塞连接：返回 true 表示已连接或正在连接，结果在 PollConnect 中确认
	if (!Socket->Connect(*Address))
	{
		const ESocketErrors Error = SS->GetLastErrorCode();
		HandleConnectFailed(FString::Printf(
			TEXT("连接 %s 失败（代码 %d）：%s / Failed to connect to %s (code %d): %s"),
			*TargetDescription, static_cast<int32>(Error), SS->GetSocketError(Error),
			*TargetDescription, static_cast<int32>(Error), SS->GetSocketError(Error)));
	}
}

void ATCPClient::DisconnectTCP()
{
	// 主动断开取消自动重连，且不广播 OnTCPDisconnected，避免蓝图在事件里回调 Disconnect 造成递归
	CancelReconnectTimer();
	CurrentReconnectAttempt = 0;
	ReleaseSocket();
}

void ATCPClient::SetAutoReconnect(bool bEnable, float RetryIntervalSeconds, int32 MaxRetryAttempts)
{
	bAutoReconnectEnabled = bEnable;
	AutoReconnectInterval = FMath::Max(0.2f, RetryIntervalSeconds);
	AutoReconnectMaxAttempts = FMath::Max(0, MaxRetryAttempts);

	if (!bAutoReconnectEnabled)
	{
		CancelReconnectTimer();
		CurrentReconnectAttempt = 0;
	}
}

bool ATCPClient::IsTCPConnected() const
{
	return bIsConnected;
}

FString ATCPClient::GetLastTCPError() const
{
	return LastError;
}

/* ================= 轮询 ================= */

void ATCPClient::Poll()
{
	if (bIsConnecting)
	{
		if (Socket)
		{
			PollConnect();
		}
		else if (FPlatformTime::Seconds() - ConnectStartTime > ConnectTimeoutSeconds)
		{
			// 域名解析阶段超时
			HandleConnectFailed(FString::Printf(TEXT("解析主机超时：%s / Timed out resolving host: %s"), *TargetDescription, *TargetDescription));
		}
		return;
	}

	if (!bIsConnected || !Socket)
	{
		return;
	}

	if (SendQueue.Num() > 0 && !FlushSend())
	{
		return;
	}

	PollReceive();
}

void ATCPClient::PollConnect()
{
	// 可写表示连接已建立
	if (Socket->Wait(ESocketWaitConditions::WaitForWrite, FTimespan::Zero()))
	{
		bIsConnecting = false;
		bIsConnected = true;
		CurrentReconnectAttempt = 0;
		ReadBuffer.SetNumUninitialized(TCPReadChunkSize);
		LineBuffer.Reset();
		LastError.Empty();

		OnTCPConnected.Broadcast();
		return;
	}

	// Windows 下连接失败通过错误状态报告；该检查可能耗时约 2ms，因此降频执行
	if ((++ConnectPollCount % TCPConnectErrorCheckInterval) == 0 && Socket->GetConnectionState() == SCS_ConnectionError)
	{
		HandleConnectFailed(FString::Printf(
			TEXT("无法连接 %s：连接被拒绝或目标不可达 / Cannot connect to %s: connection refused or unreachable."),
			*TargetDescription, *TargetDescription));
		return;
	}

	if (FPlatformTime::Seconds() - ConnectStartTime > ConnectTimeoutSeconds)
	{
		HandleConnectFailed(FString::Printf(TEXT("连接超时：%s / Connection timed out: %s"), *TargetDescription, *TargetDescription));
	}
}

void ATCPClient::PollReceive()
{
	// 蓝图事件中可能断开、重连或销毁 Actor，序号变化后立即退出
	const uint32 Serial = ConnectionSerial;

	for (int32 ReadIndex = 0; ReadIndex < TCPMaxReadsPerPoll; ++ReadIndex)
	{
		int32 BytesRead = 0;
		if (!Socket->Recv(ReadBuffer.GetData(), ReadBuffer.Num(), BytesRead))
		{
			// 流式 Socket：recv 返回 0 表示对端正常关闭，其它为网络错误
			ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
			const ESocketErrors Error = SS ? SS->GetLastErrorCode() : SE_NO_ERROR;

			if (Error == SE_NO_ERROR || Error == SE_EWOULDBLOCK)
			{
				HandleConnectionLost(TEXT("服务器关闭了连接 / Connection closed by server."));
			}
			else
			{
				HandleConnectionLost(FString::Printf(
					TEXT("连接中断（代码 %d）：%s / Connection lost (code %d): %s"),
					static_cast<int32>(Error), SS->GetSocketError(Error),
					static_cast<int32>(Error), SS->GetSocketError(Error)));
			}
			return;
		}

		if (BytesRead <= 0)
		{
			// 当前没有更多数据
			return;
		}

		if (ReceiveFraming == ETCPMessageFraming::None)
		{
			DispatchChunk(ReadBuffer.GetData(), BytesRead);

			if (Serial != ConnectionSerial)
			{
				return;
			}
		}
		else
		{
			LineBuffer.Append(ReadBuffer.GetData(), BytesRead);

			// 先拆出所有完整行，再统一广播，避免事件回调中修改缓冲区
			TArray<TArray<uint8>> CompletedLines;
			int32 LineStart = 0;
			for (int32 Index = 0; Index < LineBuffer.Num(); ++Index)
			{
				if (LineBuffer[Index] != '\n')
				{
					continue;
				}

				int32 LineEnd = Index;
				if (LineEnd > LineStart && LineBuffer[LineEnd - 1] == '\r')
				{
					--LineEnd;
				}

				TArray<uint8> LineBytes;
				const int32 LineLen = LineEnd - LineStart;
				if (LineLen > 0)
				{
					LineBytes.SetNumUninitialized(LineLen);
					FMemory::Memcpy(LineBytes.GetData(), LineBuffer.GetData() + LineStart, LineLen);
				}
				CompletedLines.Add(MoveTemp(LineBytes));
				LineStart = Index + 1;
			}

			if (LineStart > 0)
			{
				RemoveLeadingBytesNoShrink(LineBuffer, LineStart);
			}

			if (LineBuffer.Num() > TCPMaxLineBytes)
			{
				LineBuffer.Reset();
				ReportError(TEXT("单行数据超过 1 MB 仍未收到换行符，已丢弃 / Line exceeded 1 MB without a line feed and was discarded."));
				if (Serial != ConnectionSerial)
				{
					return;
				}
			}

			for (const TArray<uint8>& Line : CompletedLines)
			{
				DispatchChunk(Line.GetData(), Line.Num());

				if (Serial != ConnectionSerial)
				{
					return;
				}
			}
		}

		if (BytesRead < ReadBuffer.Num())
		{
			// 本次已读空
			return;
		}
	}
}

/* ================= 发送 ================= */

bool ATCPClient::SendTCP(const FString& Message, EUDPDataFormat DataFormat, bool bAppendNewLine)
{
	if (!Socket || !bIsConnected)
	{
		ReportError(TEXT("TCP 未连接，无法发送 / TCP is not connected; cannot send."));
		return false;
	}

	TArray<uint8> Payload;
	FString ConvertError;
	if (!SuperToolDataFormat::StringToBytes(Message, DataFormat, Payload, ConvertError))
	{
		ReportError(ConvertError);
		return false;
	}

	if (bAppendNewLine)
	{
		Payload.Add('\n');
	}

	return SendTCPBytes(Payload);
}

bool ATCPClient::SendTCPBytes(const TArray<uint8>& Data)
{
	if (!Socket || !bIsConnected)
	{
		ReportError(TEXT("TCP 未连接，无法发送 / TCP is not connected; cannot send."));
		return false;
	}

	if (Data.Num() == 0)
	{
		LastError.Empty();
		return true;
	}

	if (SendQueue.Num() + Data.Num() > TCPMaxSendQueueBytes)
	{
		ReportError(TEXT("TCP 发送队列已满（8 MB），服务器接收过慢 / TCP send queue is full (8 MB); the server is not reading fast enough."));
		return false;
	}

	SendQueue.Append(Data);

	if (!FlushSend())
	{
		return false;
	}

	LastError.Empty();
	return true;
}

void ATCPClient::DispatchChunk(const uint8* Data, int32 Num)
{
	const uint32 Serial = ConnectionSerial;

	if (OnTCPBytesReceived.IsBound())
	{
		TArray<uint8> RawCopy;
		if (Data && Num > 0)
		{
			RawCopy.SetNumUninitialized(Num);
			FMemory::Memcpy(RawCopy.GetData(), Data, Num);
		}
		OnTCPBytesReceived.Broadcast(RawCopy);
		if (Serial != ConnectionSerial)
		{
			return;
		}
	}

	if (OnTCPDataReceived.IsBound())
	{
		const FString Message = SuperToolDataFormat::BytesToString(Data, Num, ReceiveFormat);
		OnTCPDataReceived.Broadcast(Message);
	}
}

bool ATCPClient::FlushSend()
{
	int32 Offset = 0;

	while (Offset < SendQueue.Num())
	{
		int32 BytesSent = 0;
		if (!Socket->Send(SendQueue.GetData() + Offset, SendQueue.Num() - Offset, BytesSent))
		{
			ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
			const ESocketErrors Error = SS ? SS->GetLastErrorCode() : SE_NO_ERROR;

			if (Error == SE_EWOULDBLOCK || Error == SE_NO_ERROR)
			{
				// 系统发送缓冲区已满，剩余数据下次轮询再发
				break;
			}

			HandleConnectionLost(FString::Printf(
				TEXT("TCP 发送失败（代码 %d）：%s / TCP send failed (code %d): %s"),
				static_cast<int32>(Error), SS->GetSocketError(Error),
				static_cast<int32>(Error), SS->GetSocketError(Error)));
			return false;
		}

		if (BytesSent <= 0)
		{
			break;
		}

		Offset += BytesSent;
	}

	if (Offset > 0)
	{
		RemoveLeadingBytesNoShrink(SendQueue, Offset);
	}

	return true;
}

/* ================= 释放 / 错误 ================= */

void ATCPClient::ReleaseSocket()
{
	// 序号递增，使挂起的域名解析结果与事件循环失效
	++ConnectionSerial;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PollTimer);
	}
	PollTimer.Invalidate();

	if (Socket)
	{
		if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
		{
			Socket->Close();
			SS->DestroySocket(Socket);
		}
		Socket = nullptr;
	}

	// 断开后释放缓冲区内存
	ReadBuffer.Empty();
	LineBuffer.Empty();
	SendQueue.Empty();

	bIsConnected = false;
	bIsConnecting = false;
}

void ATCPClient::HandleConnectionLost(const FString& Reason)
{
	// 先释放再广播，蓝图可在事件中直接重连
	ReleaseSocket();
	LastError = Reason;
	OnTCPDisconnected.Broadcast(Reason);

	if (!bIsConnected && !bIsConnecting)
	{
		TryScheduleReconnect();
	}
}

void ATCPClient::HandleConnectFailed(const FString& Reason)
{
	ReleaseSocket();
	ReportError(Reason);

	if (!bIsConnected && !bIsConnecting)
	{
		TryScheduleReconnect();
	}
}

void ATCPClient::TryScheduleReconnect()
{
	if (!bAutoReconnectEnabled || LastHost.IsEmpty() || LastPort < 1)
	{
		return;
	}

	if (AutoReconnectMaxAttempts > 0 && CurrentReconnectAttempt >= AutoReconnectMaxAttempts)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	CancelReconnectTimer();
	World->GetTimerManager().SetTimer(ReconnectTimerHandle, this, &ATCPClient::HandleReconnectTimer, AutoReconnectInterval, false);
}

void ATCPClient::CancelReconnectTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReconnectTimerHandle);
	}
	ReconnectTimerHandle.Invalidate();
}

void ATCPClient::HandleReconnectTimer()
{
	if (!bAutoReconnectEnabled || bIsConnected || bIsConnecting || LastHost.IsEmpty() || LastPort < 1)
	{
		return;
	}

	++CurrentReconnectAttempt;
	OnTCPReconnecting.Broadcast(CurrentReconnectAttempt);

	// 允许蓝图在 OnTCPReconnecting 中取消自动重连或手动发起连接
	if (!bAutoReconnectEnabled || bIsConnected || bIsConnecting)
	{
		return;
	}

	ConnectInternal(LastHost, LastPort, ReceiveFormat, ReceiveFraming, ConnectTimeoutSeconds, false);
}

void ATCPClient::ReportError(const FString& InError)
{
	LastError = InError;
	OnTCPError.Broadcast(InError);
}
