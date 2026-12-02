#include "Blueprint/SuperToolWebSocketClient.h"
#include "Async/Async.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Modules/ModuleManager.h"
#include "IWebSocket.h"
#include "Core/SuperToolDataFormat.h"

#if WITH_WEBSOCKETS
#include "WebSocketsModule.h"
#endif

ASuperToolWebSocketClient::ASuperToolWebSocketClient()
{
	// 事件驱动，不需要 Tick
	PrimaryActorTick.bCanEverTick = false;
}

void ASuperToolWebSocketClient::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelReconnectTimer();
	ReleaseSocket(true, 1000, TEXT("Actor end play"));

	Super::EndPlay(EndPlayReason);
}

void ASuperToolWebSocketClient::BeginDestroy()
{
	// 兜底释放（幂等），不依赖 World
	ReconnectTimerHandle.Invalidate();
	ReleaseSocket(true, 1000, TEXT("Actor destroyed"));

	Super::BeginDestroy();
}

/* ================= 连接 ================= */

bool ASuperToolWebSocketClient::ConnectWebSocket(const FString& URL)
{
	const TMap<FString, FString> EmptyHeaders;
	return ConnectInternal(URL, EmptyHeaders, FString(), true);
}

bool ASuperToolWebSocketClient::ConnectWebSocketWithHeaders(const FString& URL, const TMap<FString, FString>& Headers, const FString& Protocol)
{
	return ConnectInternal(URL, Headers, Protocol, true);
}

bool ASuperToolWebSocketClient::ConnectInternal(const FString& URL, const TMap<FString, FString>& Headers, const FString& Protocol, bool bResetRetryCount)
{
	LastError.Empty();
	CancelReconnectTimer();

	if (bResetRetryCount)
	{
		CurrentReconnectAttempt = 0;
	}

	// 重复连接时先关闭旧连接，保证只有一个活动 Socket
	ReleaseSocket(true, 1000, TEXT("Client reconnect"));

	const FString TrimmedURL = URL.TrimStartAndEnd();
	if (TrimmedURL.IsEmpty())
	{
		ReportError(TEXT("WebSocket 地址为空 / WebSocket URL is empty."));
		return false;
	}

	if (!TrimmedURL.StartsWith(TEXT("ws://"), ESearchCase::IgnoreCase) && !TrimmedURL.StartsWith(TEXT("wss://"), ESearchCase::IgnoreCase))
	{
		ReportError(FString::Printf(TEXT("WebSocket 地址必须以 ws:// 或 wss:// 开头：%s / WebSocket URL must start with ws:// or wss://: %s"), *TrimmedURL, *TrimmedURL));
		return false;
	}

#if WITH_WEBSOCKETS
	FWebSocketsModule& WebSocketsModule = FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));

	Socket = WebSocketsModule.CreateWebSocket(TrimmedURL, Protocol, Headers);
	if (!Socket.IsValid())
	{
		ReportError(TEXT("创建 WebSocket 失败 / Failed to create WebSocket."));
		return false;
	}

	// 必须先绑定再 Connect：引擎在 Connect 时根据 OnMessage 是否已绑定决定是否派发文本消息
	ConnectedDelegateHandle = Socket->OnConnected().AddUObject(this, &ASuperToolWebSocketClient::HandleConnected);
	MessageDelegateHandle = Socket->OnMessage().AddUObject(this, &ASuperToolWebSocketClient::HandleMessage);
	ClosedDelegateHandle = Socket->OnClosed().AddUObject(this, &ASuperToolWebSocketClient::HandleClosed);
	ErrorDelegateHandle = Socket->OnConnectionError().AddUObject(this, &ASuperToolWebSocketClient::HandleConnectionError);

	ConnectionURL = TrimmedURL;
	ConnectionProtocol = Protocol;
	ConnectionHeaders = Headers;
	bIsConnecting = true;
	bIsConnected = false;

	Socket->Connect();
	return true;
#else
	ReportError(TEXT("当前平台未启用 WebSockets 模块 / WebSockets module is not enabled on this platform."));
	return false;
#endif
}

void ASuperToolWebSocketClient::DisconnectWebSocket(int32 CloseCode, const FString& Reason)
{
	// 主动断开不广播 OnWebSocketClosed，同时取消自动重连
	CancelReconnectTimer();
	CurrentReconnectAttempt = 0;
	ReleaseSocket(true, CloseCode, Reason);
}

bool ASuperToolWebSocketClient::SendWebSocketText(const FString& Message)
{
	if (!Socket.IsValid() || !bIsConnected)
	{
		ReportError(TEXT("WebSocket 未连接，无法发送 / WebSocket is not connected; cannot send."));
		return false;
	}

	// IWebSocket::Send 无返回值，这里表示“已提交给 Socket”
	Socket->Send(Message);
	LastError.Empty();
	return true;
}

bool ASuperToolWebSocketClient::SendWebSocketBytes(const TArray<uint8>& Data)
{
	if (!Socket.IsValid() || !bIsConnected)
	{
		ReportError(TEXT("WebSocket 未连接，无法发送 / WebSocket is not connected; cannot send."));
		return false;
	}

	Socket->Send(Data.GetData(), static_cast<SIZE_T>(Data.Num()), true);
	LastError.Empty();
	return true;
}

bool ASuperToolWebSocketClient::SendWebSocketHex(const FString& HexString)
{
	if (!Socket.IsValid() || !bIsConnected)
	{
		ReportError(TEXT("WebSocket 未连接，无法发送 / WebSocket is not connected; cannot send."));
		return false;
	}

	TArray<uint8> Bytes;
	FString ParseError;
	if (!SuperToolDataFormat::ParseHexString(HexString, Bytes, ParseError))
	{
		ReportError(ParseError);
		return false;
	}

	Socket->Send(Bytes.GetData(), static_cast<SIZE_T>(Bytes.Num()), true);
	LastError.Empty();
	return true;
}

void ASuperToolWebSocketClient::SetAutoReconnect(bool bEnable, float RetryIntervalSeconds, int32 MaxRetryAttempts)
{
	bAutoReconnectEnabled = bEnable;
	AutoReconnectInterval = FMath::Max(0.2f, RetryIntervalSeconds);
	AutoReconnectMaxAttempts = FMath::Max(0, MaxRetryAttempts);

	if (!bAutoReconnectEnabled)
	{
		CancelReconnectTimer();
	}
}

bool ASuperToolWebSocketClient::IsWebSocketConnected() const
{
	return bIsConnected;
}

FString ASuperToolWebSocketClient::GetWebSocketURL() const
{
	return ConnectionURL;
}

FString ASuperToolWebSocketClient::GetLastWebSocketError() const
{
	return LastError;
}

/* ================= 资源释放 ================= */

void ASuperToolWebSocketClient::ReleaseSocket(bool bRequestClose, int32 CloseCode, const FString& Reason)
{
	if (Socket.IsValid())
	{
		// 先解绑，避免 Close 之后仍收到原生回调
		Socket->OnConnected().Remove(ConnectedDelegateHandle);
		Socket->OnMessage().Remove(MessageDelegateHandle);
		Socket->OnClosed().Remove(ClosedDelegateHandle);
		Socket->OnConnectionError().Remove(ErrorDelegateHandle);

		if (bRequestClose && (bIsConnected || bIsConnecting))
		{
			Socket->Close(CloseCode, Reason);
		}

		Socket.Reset();
	}

	ConnectedDelegateHandle.Reset();
	MessageDelegateHandle.Reset();
	ClosedDelegateHandle.Reset();
	ErrorDelegateHandle.Reset();

	bIsConnected = false;
	bIsConnecting = false;
}

void ASuperToolWebSocketClient::ReportError(const FString& InError)
{
	LastError = InError;
	OnWebSocketError.Broadcast(InError);
}

/* ================= 原生回调 ================= */
// Win64 下引擎已在游戏线程派发回调；此处仍统一切回游戏线程，保证跨平台安全。

void ASuperToolWebSocketClient::HandleConnected()
{
	if (!IsInGameThread())
	{
		TWeakObjectPtr<ASuperToolWebSocketClient> WeakThis(this);
		AsyncTask(ENamedThreads::GameThread, [WeakThis]()
		{
			if (ASuperToolWebSocketClient* Self = WeakThis.Get())
			{
				Self->HandleConnected();
			}
		});
		return;
	}

	if (!Socket.IsValid())
	{
		return;
	}

	bIsConnected = true;
	bIsConnecting = false;
	CurrentReconnectAttempt = 0;
	CancelReconnectTimer();
	LastError.Empty();

	OnWebSocketConnected.Broadcast();
}

void ASuperToolWebSocketClient::HandleMessage(const FString& Message)
{
	if (!IsInGameThread())
	{
		TWeakObjectPtr<ASuperToolWebSocketClient> WeakThis(this);
		AsyncTask(ENamedThreads::GameThread, [WeakThis, Message]()
		{
			if (ASuperToolWebSocketClient* Self = WeakThis.Get())
			{
				Self->HandleMessage(Message);
			}
		});
		return;
	}

	if (!bIsConnected)
	{
		return;
	}

	OnWebSocketMessage.Broadcast(Message);
}

void ASuperToolWebSocketClient::HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean)
{
	if (!IsInGameThread())
	{
		TWeakObjectPtr<ASuperToolWebSocketClient> WeakThis(this);
		AsyncTask(ENamedThreads::GameThread, [WeakThis, StatusCode, Reason, bWasClean]()
		{
			if (ASuperToolWebSocketClient* Self = WeakThis.Get())
			{
				Self->HandleClosed(StatusCode, Reason, bWasClean);
			}
		});
		return;
	}

	if (!Socket.IsValid())
	{
		return;
	}

	// 回调期间保持 Socket 存活，防止原生广播未返回时被析构
	TSharedPtr<IWebSocket> KeepAlive = Socket;

	// 先释放再广播，蓝图可在事件中直接重连
	ReleaseSocket(false, StatusCode, Reason);

	OnWebSocketClosed.Broadcast(StatusCode, Reason, bWasClean);

	// 如果蓝图未在事件中立即手动重连，则按策略安排自动重连
	if (!bIsConnected && !bIsConnecting)
	{
		TryScheduleReconnect();
	}
}

void ASuperToolWebSocketClient::HandleConnectionError(const FString& ErrorMessage)
{
	if (!IsInGameThread())
	{
		TWeakObjectPtr<ASuperToolWebSocketClient> WeakThis(this);
		AsyncTask(ENamedThreads::GameThread, [WeakThis, ErrorMessage]()
		{
			if (ASuperToolWebSocketClient* Self = WeakThis.Get())
			{
				Self->HandleConnectionError(ErrorMessage);
			}
		});
		return;
	}

	if (!Socket.IsValid())
	{
		return;
	}

	TSharedPtr<IWebSocket> KeepAlive = Socket;

	ReleaseSocket(false, 1000, ErrorMessage);

	ReportError(ErrorMessage.IsEmpty()
		? FString(TEXT("WebSocket 连接错误 / WebSocket connection error."))
		: FString::Printf(TEXT("WebSocket 连接错误：%s / WebSocket connection error: %s"), *ErrorMessage, *ErrorMessage));

	if (!bIsConnected && !bIsConnecting)
	{
		TryScheduleReconnect();
	}
}

void ASuperToolWebSocketClient::TryScheduleReconnect()
{
	if (!bAutoReconnectEnabled || ConnectionURL.IsEmpty())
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
	World->GetTimerManager().SetTimer(ReconnectTimerHandle, this, &ASuperToolWebSocketClient::HandleReconnectTimer, AutoReconnectInterval, false);
}

void ASuperToolWebSocketClient::CancelReconnectTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReconnectTimerHandle);
	}
	ReconnectTimerHandle.Invalidate();
}

void ASuperToolWebSocketClient::HandleReconnectTimer()
{
	ReconnectTimerHandle.Invalidate();

	if (!bAutoReconnectEnabled || bIsConnected || bIsConnecting || ConnectionURL.IsEmpty())
	{
		return;
	}

	++CurrentReconnectAttempt;
	OnWebSocketReconnecting.Broadcast(CurrentReconnectAttempt);

	if (!bIsConnected && !bIsConnecting)
	{
		const FString SavedURL = ConnectionURL;
		const FString SavedProtocol = ConnectionProtocol;
		const TMap<FString, FString> SavedHeaders = ConnectionHeaders;
		ConnectInternal(SavedURL, SavedHeaders, SavedProtocol, false);
	}
}
