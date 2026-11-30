#pragma once

#include "CoreMinimal.h"
#include "SuperToolActor.h"
#include "UDP.h"
#include "SerialPort.generated.h"

/**
 * Serial port parity bit setting.
 * 串口校验位设置。
 */
UENUM(BlueprintType)
enum class ESerialParity : uint8
{
	/** No parity bit. / 无校验位。 */
	None  UMETA(DisplayName = "None", ToolTip = "No parity bit. / 无校验位。"),
	/** Odd parity. / 奇校验。 */
	Odd   UMETA(DisplayName = "Odd", ToolTip = "Odd parity. / 奇校验。"),
	/** Even parity. / 偶校验。 */
	Even  UMETA(DisplayName = "Even", ToolTip = "Even parity. / 偶校验。"),
	/** Mark parity. / 标记校验。 */
	Mark  UMETA(DisplayName = "Mark", ToolTip = "Mark parity. / 标记校验。"),
	/** Space parity. / 空格校验。 */
	Space UMETA(DisplayName = "Space", ToolTip = "Space parity. / 空格校验。")
};

/** Serial hardware/software flow control. / 串口硬件或软件流控。 */
UENUM(BlueprintType)
enum class ESerialFlowControl : uint8
{
	None     UMETA(DisplayName = "None", ToolTip = "No flow control. / 无流控。"),
	Software UMETA(DisplayName = "Software (XON/XOFF)", ToolTip = "Software XON/XOFF flow control. / 软件 XON/XOFF 流控。"),
	Hardware UMETA(DisplayName = "Hardware (RTS/CTS)", ToolTip = "Hardware RTS/CTS flow control. / 硬件 RTS/CTS 流控。")
};

/**
 * Serial port stop bits setting.
 * 串口停止位设置。
 */
UENUM(BlueprintType)
enum class ESerialStopBits : uint8
{
	/** 1 stop bit. / 1 位停止位。 */
	One          UMETA(DisplayName = "1", ToolTip = "1 stop bit. / 1 位停止位。"),
	/** 1.5 stop bits. / 1.5 位停止位。 */
	OnePointFive UMETA(DisplayName = "1.5", ToolTip = "1.5 stop bits. / 1.5 位停止位。"),
	/** 2 stop bits. / 2 位停止位。 */
	Two          UMETA(DisplayName = "2", ToolTip = "2 stop bits. / 2 位停止位。")
};

/**
 * How incoming serial bytes are split into Blueprint events.
 * 串口接收字节流的消息拆分方式。
 */
UENUM(BlueprintType)
enum class ESerialFraming : uint8
{
	/** Deliver data as it arrives. / 收到多少数据就触发多少，不拆分。 */
	None    UMETA(DisplayName = "None (Raw Stream)", ToolTip = "Deliver data as it arrives; one message may be split or merged. / 收到多少数据就触发多少，一条消息可能被拆分或合并。"),
	/** One event per line ending with LF; a trailing CR is removed. / 按换行符 LF 拆分，每行触发一次，自动去掉行尾 CR。 */
	NewLine UMETA(DisplayName = "New Line (LF)", ToolTip = "One event per line ending with LF; a trailing CR is removed. / 按换行符 LF 拆分，每行触发一次，自动去掉行尾 CR。")
};

/** Fired when decoded serial data is received. 收到解码后的串口数据时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSerialDataReceivedSignature, const FString&, Message);

/** Fired when raw serial bytes are received. 收到串口原始字节数据时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSerialBytesReceivedSignature, const TArray<uint8>&, Data);

/** Fired when a serial port error occurs (including device unplugged). 串口发生错误（含设备拔出）时触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSerialErrorSignature, const FString&, ErrorMessage);

/** Fired after the serial port is opened. 串口成功打开后触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSerialOpenedSignature, const FString&, PortName);

/** Fired after the serial port is closed. 串口关闭后触发。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSerialClosedSignature, const FString&, PortName);

/** Port metadata returned by serial port enumeration. 串口枚举返回的设备信息。 */
USTRUCT(BlueprintType)
struct SUPERTOOL_API FSerialPortInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Serial")
	FString PortName;

	UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Serial")
	FString Description;

	UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Serial")
	FString HardwareId;
};

/**
 * Lightweight Win64 serial port (COM) actor for hardware, Arduino, PLC, and show-control integration.
 * Non-blocking, no extra threads, polled only while open, and automatically closed on EndPlay / destruction.
 * 轻量级 Win64 串口（COM）通信 Actor，适用于 Arduino、PLC、传感器与展厅中控对接。
 * 非阻塞、不创建额外线程，仅在串口打开期间轮询，Actor 结束或销毁时自动释放端口。
 *
 * Usage / 用法：Open Serial Port -> On Serial Data Received / Send Serial。
 * 继承关系：ASerialPort -> ASuperToolActor -> AActor。
 * Inheritance: ASerialPort -> ASuperToolActor -> AActor.
 */
UCLASS(Blueprintable, meta = (DisplayName = "SuperTool Serial Port"))
class SUPERTOOL_API ASerialPort : public ASuperToolActor
{
	GENERATED_BODY()

public:
	ASerialPort();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void BeginDestroy() override;

public:
	/**
	 * Whether the serial port is currently open.
	 * 串口当前是否已打开。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "SuperTool|Serial")
	bool bIsOpen = false;

	/**
	 * List currently available COM ports on this machine (e.g. COM1, COM3, COM12), sorted by port number.
	 * 获取本机当前可用的 COM 串口列表（如 COM1、COM3、COM12），按端口号升序排列。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Get Available Serial Ports"))
	static TArray<FString> GetAvailableSerialPorts();

	/** List serial ports with device description and hardware identifier. / 枚举串口并返回设备描述与硬件 ID。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Get Serial Port Details"))
	static TArray<FSerialPortInfo> GetSerialPortDetails();

	/**
	 * Open a COM port and start event-driven receiving. Calling it again closes the previous port first.
	 * 打开指定 COM 串口并启动事件接收；重复调用会先关闭旧端口。
	 *
	 * @param PortName Port name such as "COM3", "COM12", or "3". 串口名称，如 "COM3"、"COM12" 或 "3"。
	 * @param BaudRate Baud rate, e.g. 9600, 115200. 波特率，如 9600、115200。
	 * @param DataFormat Format used to decode received data for On Serial Data Received. 接收数据的解码格式。
	 * @param Framing How incoming bytes are split into messages. 接收数据的拆分方式。
	 * @param DataBits Data bits (5-8, usually 8). 数据位（5–8，通常为 8）。
	 * @param Parity Parity bit setting. 校验位设置。
	 * @param StopBits Stop bits setting. 停止位设置。
	 * @return True if the port was opened and configured successfully. 打开并配置成功返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Open Serial Port"))
	bool OpenSerialPort(
		const FString& PortName,
		int32 BaudRate = 9600,
		EUDPDataFormat DataFormat = EUDPDataFormat::UTF8,
		ESerialFraming Framing = ESerialFraming::None,
		int32 DataBits = 8,
		ESerialParity Parity = ESerialParity::None,
		ESerialStopBits StopBits = ESerialStopBits::One
	);

	/** Open a serial port with software/hardware flow control. / 使用软件或硬件流控打开串口。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Open Serial Port Advanced"))
	bool OpenSerialPortAdvanced(
		const FString& PortName,
		int32 BaudRate = 9600,
		EUDPDataFormat DataFormat = EUDPDataFormat::UTF8,
		ESerialFraming Framing = ESerialFraming::None,
		int32 DataBits = 8,
		ESerialParity Parity = ESerialParity::None,
		ESerialStopBits StopBits = ESerialStopBits::One,
		ESerialFlowControl FlowControl = ESerialFlowControl::None
	);

	/**
	 * Close the serial port and release the OS handle. Safe to call multiple times.
	 * 关闭串口并释放系统句柄，可安全重复调用。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Close Serial Port"))
	void CloseSerialPort();

	/**
	 * Send a string over the serial port (supports UTF-8, ANSI, ASCII, and HEX formats).
	 * 通过串口发送字符串（支持 UTF-8、ANSI、ASCII 与 HEX 格式）。
	 *
	 * @param Message Text or HEX string to send. 要发送的文本或十六进制字符串。
	 * @param DataFormat Encoding used for the payload. 负载编码格式。
	 * @param bAppendNewLine Append a line feed (LF) after the payload. 是否在末尾追加换行符（LF）。
	 * @return True if all bytes were written successfully. 全部字节发送成功返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Send Serial"))
	bool SendSerial(const FString& Message, EUDPDataFormat DataFormat = EUDPDataFormat::UTF8, bool bAppendNewLine = false);

	/**
	 * Send a raw byte array over the serial port.
	 * 通过串口发送原始二进制字节数组。
	 *
	 * @param Data Raw bytes to transmit. 要发送的原始字节数组。
	 * @return True if all bytes were written successfully. 全部字节发送成功返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Send Serial Bytes"))
	bool SendSerialBytes(const TArray<uint8>& Data);

	/**
	 * Clear pending unread and unsent data in the OS serial buffers.
	 * 清空系统串口的接收与发送缓冲区。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Flush Serial Buffers"))
	void FlushSerialBuffers();

	/** Clear only unread input bytes. / 仅清空未读取的输入字节。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Flush Serial Input"))
	void FlushSerialInput();

	/** Clear only pending output bytes. / 仅清空待发送的输出字节。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Flush Serial Output"))
	void FlushSerialOutput();

	/** Return bytes currently waiting in the input buffer. / 返回输入缓冲区当前可读取字节数。 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Available Serial Bytes"))
	int32 GetAvailableSerialBytes();

	/** Read raw bytes without blocking longer than the configured timeout. / 按数量读取原始字节，不超过配置的超时时间。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Read Serial Bytes"))
	bool ReadSerialBytes(int32 Size, TArray<uint8>& OutData);

	/** Read text using the selected encoding. / 按指定编码读取文本。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Read Serial String"))
	bool ReadSerialString(int32 Size, bool bUTF8, FString& OutText);

	/** Read one line terminated by a custom delimiter. / 按自定义结束符读取一行文本。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Read Serial Line"))
	bool ReadSerialLine(int32 MaxLength, const FString& EndOfLine, bool bUTF8, FString& OutText);

	/** Read all complete lines currently available. / 读取当前已完整接收的所有行。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Read Serial Lines"))
	TArray<FString> ReadSerialLines(int32 MaxLength, const FString& EndOfLine, bool bUTF8);

	/** Wait for data up to the configured timeout. Avoid calling every frame. / 按配置超时时间等待数据，避免每帧调用。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Wait For Serial Data"))
	bool WaitForSerialData();

	/** Wait for the transmission time of a number of bytes. / 等待指定字节数对应的传输时间。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Wait Serial Byte Times"))
	void WaitSerialByteTimes(int32 Count);

	/** Send a serial break signal for the given milliseconds. / 发送指定毫秒数的 Break 信号。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Send Serial Break"))
	bool SendSerialBreak(int32 DurationMilliseconds);

	/** Set the break line state. / 设置 Break 线路状态。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial Break"))
	bool SetSerialBreak(bool bEnabled = true);

	/** Set RTS line state. / 设置 RTS 线路状态。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial RTS"))
	bool SetSerialRTS(bool bEnabled = true);

	/** Set DTR line state. / 设置 DTR 线路状态。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial DTR"))
	bool SetSerialDTR(bool bEnabled = true);

	/** Query modem control line states. / 查询调制解调器控制线路状态。 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Serial Line States"))
	void GetSerialLineStates(bool& bCTS, bool& bDSR, bool& bRI, bool& bCD);

	/**
	 * Whether the serial port is currently open.
	 * 串口当前是否已打开。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Is Serial Port Open"))
	bool IsSerialPortOpen() const;

	/**
	 * Get the normalized port name of the currently open (or last opened) port, e.g. "COM3".
	 * 获取当前已打开（或最近打开）的标准化端口名称，例如 "COM3"。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Serial Port Name"))
	FString GetPortName() const;

	/**
	 * Get the last serial port error message; cleared after a successful operation.
	 * 获取最近一次串口错误信息，成功操作后自动清除。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Last Serial Error"))
	FString GetLastSerialError() const;

	/** Set/read the port name at runtime. / 运行时设置或读取串口名称。 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial Port Name"))
	bool SetSerialPortName(const FString& PortName);

	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Serial Baud Rate"))
	int32 GetSerialBaudRate() const;

	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial Baud Rate"))
	bool SetSerialBaudRate(int32 BaudRate);

	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial Data Bits"))
	bool SetSerialDataBits(int32 DataBits);

	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Serial Data Bits"))
	int32 GetSerialDataBits() const;

	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial Parity"))
	bool SetSerialParity(ESerialParity Parity);

	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Serial Parity"))
	ESerialParity GetSerialParity() const;

	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial Stop Bits"))
	bool SetSerialStopBits(ESerialStopBits StopBits);

	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Serial Stop Bits"))
	ESerialStopBits GetSerialStopBits() const;

	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial Flow Control"))
	bool SetSerialFlowControl(ESerialFlowControl FlowControl);

	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Serial Flow Control"))
	ESerialFlowControl GetSerialFlowControl() const;

	UFUNCTION(BlueprintCallable, Category = "SuperTool|Serial", meta = (DisplayName = "Set Serial Timeout"))
	bool SetSerialTimeout(int32 TimeoutMilliseconds);

	UFUNCTION(BlueprintPure, Category = "SuperTool|Serial", meta = (DisplayName = "Get Serial Timeout"))
	int32 GetSerialTimeout() const;

	/**
	 * Fired when decoded data arrives (string formatted according to DataFormat and Framing).
	 * 收到解码后的数据时触发（按 DataFormat 与 Framing 格式化）。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|Serial")
	FSerialDataReceivedSignature OnSerialDataReceived;

	/**
	 * Fired when raw bytes arrive (respects Framing; zero overhead when unbound).
	 * 收到原始字节数据时触发（受 Framing 拆分规则影响；未绑定时无额外开销）。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|Serial")
	FSerialBytesReceivedSignature OnSerialBytesReceived;

	/**
	 * Fired when a serial port error occurs (open failure, write failure, or device disconnect).
	 * 串口发生错误（打开失败、写入失败或设备拔出）时触发。
	 */
	UPROPERTY(BlueprintAssignable, Category = "SuperTool|Serial")
	FSerialErrorSignature OnSerialError;

	UPROPERTY(BlueprintAssignable, Category = "SuperTool|Serial")
	FSerialOpenedSignature OnSerialOpened;

	UPROPERTY(BlueprintAssignable, Category = "SuperTool|Serial")
	FSerialClosedSignature OnSerialClosed;

private:
	/** Timer callback that polls the OS receive buffer without blocking. 非阻塞轮询系统接收缓冲区的定时器回调。 */
	void PollReceive();

	/** Deliver one framed/raw chunk to Blueprint delegates. 将一个数据块派发给蓝图事件。 */
	void DispatchChunk(const uint8* Data, int32 Num);

	/** Close OS handle and stop polling timer. 关闭系统句柄并停止轮询定时器。 */
	void ReleasePort();

	/** Store and broadcast error; optionally closes port on fatal hardware disconnect. 记录并广播错误，致命硬件断开时自动关闭串口。 */
	void ReportError(const FString& InError, bool bClosePort = false);
	bool OpenSerialPortInternal(const FString& PortName, int32 BaudRate, EUDPDataFormat DataFormat, ESerialFraming Framing, int32 DataBits, ESerialParity Parity, ESerialStopBits StopBits, ESerialFlowControl FlowControl);

	/** Normalize user port input ("3", "com12", "\\.\COM12") to display name ("COM12") and Win32 device path ("\\.\COM12"). */
	static bool NormalizePortName(const FString& Input, FString& OutDisplayName, FString& OutDevicePath);

	/** Underlying OS serial handle (HANDLE on Win64), stored as opaque void* to avoid Windows.h in header. */
	void* SerialHandle = nullptr;

	/** Polling timer, active only while open. 轮询定时器，仅串口打开期间运行。 */
	FTimerHandle PollTimer;

	/** Incremented on every open / close to safely abort polling if Blueprint closes port inside an event. */
	uint32 PortSerial = 0;

	/** Current receive format and framing. 当前接收解码格式与拆分方式。 */
	EUDPDataFormat ReceiveFormat = EUDPDataFormat::UTF8;
	ESerialFraming ReceiveFraming = ESerialFraming::None;
	ESerialFlowControl CurrentFlowControl = ESerialFlowControl::None;

	/** Normalized display name of the port (e.g. "COM3"). 标准化串口名（如 "COM3"）。 */
	FString CurrentPortName;

	/** Reused read buffer, allocated only while open. 复用的读缓冲区，仅打开期间分配。 */
	TArray<uint8> ReadBuffer;

	/** Partial line kept between reads in NewLine framing mode. 按行拆分时跨次读取保留的半行数据。 */
	TArray<uint8> LineBuffer;

	/** Last error message. 最近一次错误信息。 */
	FString LastError;

	int32 CurrentBaudRate = 9600;
	int32 RequestTimeoutMilliseconds = 0;
	int32 CurrentDataBits = 8;
	ESerialParity CurrentParity = ESerialParity::None;
	ESerialStopBits CurrentStopBits = ESerialStopBits::One;
};
