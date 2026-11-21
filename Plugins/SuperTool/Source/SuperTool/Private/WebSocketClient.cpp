#include "WebSocketClient.h"
#include "Async/Async.h"
#include "Modules/ModuleManager.h"
#include "IWebSocket.h"

#if WITH_WEBSOCKETS
#include "WebSocketsModule.h"
#endif

AWebSocketClient::AWebSocketClient()
{
	// 事件驱动，不需要 Tick
	PrimaryActorTick.bCanEverTick = false;
}

void AWebSocketClient::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseSocket(true, 1000, TEXT("Actor end play"));

	Super::EndPlay(EndPlayReason);
}

void AWebSocketClient::BeginDestroy()
{
	// 兜底释放（幂等），不依赖 World
	ReleaseSocket(true, 1000, TEXT("Actor destroyed"));

	Super::BeginDestroy();
}

/* ================= 连接 ================= */

bool AWebSocketClient::ConnectWebSocket(const FString& URL)
{
	LastError.Empty();

	// 重复连接时先关闭旧连接，保证只有一个活动 Socket
	ReleaseSocket(true, 1000, TEXT("Client reconnect"));

	if (URL.IsEmpty())
	{
		ReportError(TEXT("WebSocket 地址为空 / WebSocket URL is empty."));
		return false;
	}

	if (!URL.StartsWith(TEXT("ws://"), ESearchCase::IgnoreCase) && !URL.StartsWith(TEXT("wss://"), ESearchCase::IgnoreCase))
	{
		ReportError(FString::Printf(TEXT("WebSocket 地址必须以 ws:// 或 wss:// 开头：%s / WebSocket URL must start with ws:// or wss://: %s"), *URL, *URL));
		return false;
	}

#if WITH_WEBSOCKETS
	FWebSocketsModule& WebSocketsModule = FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));

	Socket = WebSocketsModule.CreateWebSocket(URL);
	if (!Socket.IsValid())
	{
		ReportError(TEXT("创建 WebSocket 失败 / Failed to create WebSocket."));
		return false;
	}

	// 必须先绑定再 Connect：引擎在 Connect 时根据 OnMessage 是否已绑定决定是否派发文本消息
	ConnectedDelegateHandle = Socket->OnConnected().AddUObject(this, &AWebSocketClient::HandleConnected);
	MessageDelegateHandle = Socket->OnMessage().AddUObject(this, &AWebSocketClient::HandleMessage);
	ClosedDelegateHandle = Socket->OnClosed().AddUObject(this, &AWebSocketClient::HandleClosed);
	ErrorDelegateHandle = Socket->OnConnectionError().AddUObject(this, &AWebSocketClient::HandleConnectionError);

	ConnectionURL = URL;
	bIsConnecting = true;
	bIsConnected = false;

	Socket->Connect();
	return true;
#else
	ReportError(TEXT("当前平台未启用 WebSockets 模块 / WebSockets module is not enabled on this platform."));
	return false;
#endif
}

void AWebSocketClient::DisconnectWebSocket(int32 CloseCode, const FString& Reason)
{
	// 主动断开不广播 OnWebSocketClosed，避免蓝图在事件里回调 Disconnect 造成递归
	ReleaseSocket(true, CloseCode, Reason);
}

bool AWebSocketClient::SendWebSocketText(const FString& Message)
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

bool AWebSocketClient::IsWebSocketConnected() const
{
	return bIsConnected;
}

FString AWebSocketClient::GetWebSocketURL() const
{
	return ConnectionURL;
}

FString AWebSocketClient::GetLastWebSocketError() const
{
	return LastError;
}

/* ================= 资源释放 ================= */

void AWebSocketClient::ReleaseSocket(bool bRequestClose, int32 CloseCode, const FString& Reason)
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

void AWebSocketClient::ReportError(const FString& InError)
{
	LastError = InError;
	OnWebSocketError.Broadcast(InError);
}

/* ================= 原生回调 ================= */
// Win64 下引擎已在游戏线程派发回调；此处仍统一切回游戏线程，保证跨平台安全。

void AWebSocketClient::HandleConnected()
{
	if (!IsInGameThread())
	{
		TWeakObjectPtr<AWebSocketClient> WeakThis(this);
		AsyncTask(ENamedThreads::GameThread, [WeakThis]()
		{
			if (AWebSocketClient* Self = WeakThis.Get())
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
	LastError.Empty();

	OnWebSocketConnected.Broadcast();
}

void AWebSocketClient::HandleMessage(const FString& Message)
{
	if (!IsInGameThread())
	{
		TWeakObjectPtr<AWebSocketClient> WeakThis(this);
		AsyncTask(ENamedThreads::GameThread, [WeakThis, Message]()
		{
			if (AWebSocketClient* Self = WeakThis.Get())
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

void AWebSocketClient::HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean)
{
	if (!IsInGameThread())
	{
		TWeakObjectPtr<AWebSocketClient> WeakThis(this);
		AsyncTask(ENamedThreads::GameThread, [WeakThis, StatusCode, Reason, bWasClean]()
		{
			if (AWebSocketClient* Self = WeakThis.Get())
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
}

void AWebSocketClient::HandleConnectionError(const FString& ErrorMessage)
{
	if (!IsInGameThread())
	{
		TWeakObjectPtr<AWebSocketClient> WeakThis(this);
		AsyncTask(ENamedThreads::GameThread, [WeakThis, ErrorMessage]()
		{
			if (AWebSocketClient* Self = WeakThis.Get())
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
}
