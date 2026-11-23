#include "SerialPort.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "SuperToolDataFormat.h"
#include "SuperToolCompat.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

/** Poll interval in seconds while the serial port is open. 串口打开时的轮询间隔（秒）。 */
static constexpr float SerialPollInterval = 0.01f;

/** Reused read buffer size in bytes. 单次读取缓冲区大小（字节）。 */
static constexpr int32 SerialReadChunkSize = 16 * 1024;

/** Maximum reads per poll tick to avoid stalling the game thread. 每次轮询最多读取次数，防止阻塞游戏线程。 */
static constexpr int32 SerialMaxReadsPerPoll = 8;

/** Maximum bytes kept for an unfinished line in NewLine framing mode. 按行拆分模式下未完成行的最大缓存字节数。 */
static constexpr int32 SerialMaxLineBytes = 1024 * 1024;

#if PLATFORM_WINDOWS
static FString FormatWin32Error(DWORD ErrorCode)
{
	switch (ErrorCode)
	{
	case ERROR_FILE_NOT_FOUND:
		return TEXT("端口不存在或设备未连接 / Port not found or device disconnected.");
	case ERROR_ACCESS_DENIED:
		return TEXT("端口已被其他程序占用 / Port is already in use by another application.");
	case ERROR_GEN_FAILURE:
	case ERROR_BAD_COMMAND:
	case ERROR_DEVICE_NOT_CONNECTED:
		return TEXT("串口设备已断开或被拔出 / Serial device disconnected or unplugged.");
	default:
		break;
	}

	TCHAR Buffer[512] = { 0 };
	const DWORD Length = FormatMessageW(
		FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
		nullptr,
		ErrorCode,
		0,
		Buffer,
		UE_ARRAY_COUNT(Buffer) - 1,
		nullptr);

	if (Length > 0)
	{
		FString Message(Buffer);
		Message.TrimStartAndEndInline();
		return FString::Printf(TEXT("Win32 错误 %u：%s / Win32 error %u: %s"), static_cast<uint32>(ErrorCode), *Message, static_cast<uint32>(ErrorCode), *Message);
	}

	return FString::Printf(TEXT("Win32 错误代码 %u / Win32 error code %u."), static_cast<uint32>(ErrorCode), static_cast<uint32>(ErrorCode));
}

static bool IsFatalDisconnectError(DWORD ErrorCode)
{
	switch (ErrorCode)
	{
	case ERROR_GEN_FAILURE:
	case ERROR_BAD_COMMAND:
	case ERROR_ACCESS_DENIED:
	case ERROR_INVALID_HANDLE:
	case ERROR_DEVICE_NOT_CONNECTED:
	case ERROR_OPERATION_ABORTED:
		return true;
	default:
		return false;
	}
}
#endif

ASerialPort::ASerialPort()
{
	// 使用按需启动的定时器轮询，不需要 Actor Tick
	PrimaryActorTick.bCanEverTick = false;
}

void ASerialPort::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleasePort();

	Super::EndPlay(EndPlayReason);
}

void ASerialPort::BeginDestroy()
{
	// 兜底释放（幂等）：此阶段不访问 World / TimerManager
#if PLATFORM_WINDOWS
	if (SerialHandle)
	{
		CloseHandle(static_cast<HANDLE>(SerialHandle));
		SerialHandle = nullptr;
	}
#endif

	Super::BeginDestroy();
}

/* ================= 端口枚举与名称规范化 ================= */

TArray<FString> ASerialPort::GetAvailableSerialPorts()
{
	TArray<FString> Ports;

#if PLATFORM_WINDOWS
	HKEY HKey = nullptr;
	if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &HKey) == ERROR_SUCCESS)
	{
		DWORD Index = 0;
		WCHAR ValueName[256];
		WCHAR ValueData[256];

		while (true)
		{
			DWORD NameLen = UE_ARRAY_COUNT(ValueName);
			DWORD DataSize = sizeof(ValueData);
			DWORD Type = 0;

			const LSTATUS Status = RegEnumValueW(
				HKey,
				Index++,
				ValueName,
				&NameLen,
				nullptr,
				&Type,
				reinterpret_cast<LPBYTE>(ValueData),
				&DataSize);

			if (Status == ERROR_NO_MORE_ITEMS)
			{
				break;
			}

			if (Status == ERROR_SUCCESS && Type == REG_SZ && DataSize >= sizeof(WCHAR))
			{
				// 确保以空字符结尾
				const int32 CharCount = FMath::Min<int32>(static_cast<int32>(DataSize / sizeof(WCHAR)), UE_ARRAY_COUNT(ValueData) - 1);
				ValueData[CharCount] = L'\0';
				FString Port(ValueData);
				Port.TrimStartAndEndInline();
				if (!Port.IsEmpty())
				{
					Ports.AddUnique(Port.ToUpper());
				}
			}
		}

		RegCloseKey(HKey);
	}

	// 按 COM 后的端口号数字升序排列（如 COM3 排在 COM12 之前）
	Ports.Sort([](const FString& A, const FString& B)
	{
		auto ExtractNum = [](const FString& Name) -> int32
		{
			if (Name.StartsWith(TEXT("COM"), ESearchCase::IgnoreCase))
			{
				const FString Suffix = Name.Mid(3);
				if (Suffix.IsNumeric())
				{
					return FCString::Atoi(*Suffix);
				}
			}
			return MAX_int32;
		};

		const int32 NumA = ExtractNum(A);
		const int32 NumB = ExtractNum(B);
		if (NumA != NumB)
		{
			return NumA < NumB;
		}
		return A < B;
	});
#endif

	return Ports;
}

bool ASerialPort::NormalizePortName(const FString& Input, FString& OutDisplayName, FString& OutDevicePath)
{
	FString Trimmed = Input.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return false;
	}

	// 兼容用户直接传入 "\\.\COM12"
	if (Trimmed.StartsWith(TEXT("\\\\.\\")))
	{
		Trimmed = Trimmed.Mid(4);
	}

	// 兼容用户只传入数字 "3" -> "COM3"
	if (Trimmed.IsNumeric())
	{
		const int32 PortNum = FCString::Atoi(*Trimmed);
		if (PortNum <= 0)
		{
			return false;
		}
		OutDisplayName = FString::Printf(TEXT("COM%d"), PortNum);
		OutDevicePath = FString::Printf(TEXT("\\\\.\\COM%d"), PortNum);
		return true;
	}

	// 标准 "COMx"（不区分大小写）
	if (Trimmed.StartsWith(TEXT("COM"), ESearchCase::IgnoreCase))
	{
		const FString Suffix = Trimmed.Mid(3);
		if (Suffix.IsEmpty() || !Suffix.IsNumeric())
		{
			return false;
		}
		const int32 PortNum = FCString::Atoi(*Suffix);
		if (PortNum <= 0)
		{
			return false;
		}
		OutDisplayName = FString::Printf(TEXT("COM%d"), PortNum);
		OutDevicePath = FString::Printf(TEXT("\\\\.\\COM%d"), PortNum);
		return true;
	}

	return false;
}

/* ================= 打开 / 关闭 ================= */

bool ASerialPort::OpenSerialPort(
	const FString& PortName,
	int32 BaudRate,
	EUDPDataFormat DataFormat,
	ESerialFraming Framing,
	int32 DataBits,
	ESerialParity Parity,
	ESerialStopBits StopBits)
{
	// 重复打开时先关闭旧端口
	ReleasePort();
	LastError.Empty();

#if PLATFORM_WINDOWS
	FString DisplayName;
	FString DevicePath;
	if (!NormalizePortName(PortName, DisplayName, DevicePath))
	{
		ReportError(FString::Printf(TEXT("无效的串口名称：%s（示例：COM3） / Invalid serial port name: %s (e.g. COM3)."), *PortName, *PortName));
		return false;
	}

	if (BaudRate <= 0)
	{
		ReportError(FString::Printf(TEXT("波特率必须大于 0（当前：%d） / Baud rate must be positive (got %d)."), BaudRate, BaudRate));
		return false;
	}

	if (DataBits < 5 || DataBits > 8)
	{
		ReportError(FString::Printf(TEXT("数据位必须在 5 到 8 之间（当前：%d） / Data bits must be between 5 and 8 (got %d)."), DataBits, DataBits));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		ReportError(TEXT("World 不可用，无法启动串口轮询 / World is not available; cannot start serial polling."));
		return false;
	}

	HANDLE Handle = CreateFileW(
		*DevicePath,
		GENERIC_READ | GENERIC_WRITE,
		0,
		nullptr,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		nullptr);

	if (Handle == INVALID_HANDLE_VALUE)
	{
		const DWORD Err = GetLastError();
		ReportError(FString::Printf(TEXT("无法打开 %s：%s / Failed to open %s: %s"), *DisplayName, *FormatWin32Error(Err), *DisplayName, *FormatWin32Error(Err)));
		return false;
	}

	// 配置驱动收发缓冲区（失败不致命，仅尝试优化）
	SetupComm(Handle, 16384, 16384);

	DCB Dcb = {};
	Dcb.DCBlength = sizeof(DCB);
	if (!GetCommState(Handle, &Dcb))
	{
		const DWORD Err = GetLastError();
		CloseHandle(Handle);
		ReportError(FString::Printf(TEXT("读取 %s 状态失败：%s / GetCommState failed on %s: %s"), *DisplayName, *FormatWin32Error(Err), *DisplayName, *FormatWin32Error(Err)));
		return false;
	}

	Dcb.BaudRate = static_cast<DWORD>(BaudRate);
	Dcb.ByteSize = static_cast<BYTE>(DataBits);
	Dcb.fBinary = 1;
	Dcb.fParity = (Parity != ESerialParity::None) ? 1 : 0;
	Dcb.fOutxCtsFlow = 0;
	Dcb.fOutxDsrFlow = 0;
	Dcb.fDtrControl = DTR_CONTROL_ENABLE;
	Dcb.fRtsControl = RTS_CONTROL_ENABLE;
	Dcb.fDsrSensitivity = 0;
	Dcb.fOutX = 0;
	Dcb.fInX = 0;

	switch (Parity)
	{
	case ESerialParity::Odd:  Dcb.Parity = ODDPARITY;  break;
	case ESerialParity::Even: Dcb.Parity = EVENPARITY; break;
	case ESerialParity::None:
	default:                  Dcb.Parity = NOPARITY;   break;
	}

	switch (StopBits)
	{
	case ESerialStopBits::OnePointFive: Dcb.StopBits = ONE5STOPBITS; break;
	case ESerialStopBits::Two:          Dcb.StopBits = TWOSTOPBITS;  break;
	case ESerialStopBits::One:
	default:                            Dcb.StopBits = ONESTOPBIT;   break;
	}

	if (!SetCommState(Handle, &Dcb))
	{
		const DWORD Err = GetLastError();
		CloseHandle(Handle);
		ReportError(FString::Printf(TEXT("配置 %s 参数失败（波特率 %d）：%s / SetCommState failed on %s (baud %d): %s"),
			*DisplayName, BaudRate, *FormatWin32Error(Err),
			*DisplayName, BaudRate, *FormatWin32Error(Err)));
		return false;
	}

	// 非阻塞读取超时：ReadFile 立即返回当前缓冲区已有字节，绝不卡顿游戏线程
	COMMTIMEOUTS Timeouts = {};
	Timeouts.ReadIntervalTimeout = MAXDWORD;
	Timeouts.ReadTotalTimeoutMultiplier = 0;
	Timeouts.ReadTotalTimeoutConstant = 0;
	Timeouts.WriteTotalTimeoutMultiplier = 1;
	Timeouts.WriteTotalTimeoutConstant = 50;

	if (!SetCommTimeouts(Handle, &Timeouts))
	{
		const DWORD Err = GetLastError();
		CloseHandle(Handle);
		ReportError(FString::Printf(TEXT("设置 %s 超时参数失败：%s / SetCommTimeouts failed on %s: %s"), *DisplayName, *FormatWin32Error(Err), *DisplayName, *FormatWin32Error(Err)));
		return false;
	}

	// 清空打开前的残留数据
	PurgeComm(Handle, PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);

	SerialHandle = static_cast<void*>(Handle);
	CurrentPortName = DisplayName;
	ReceiveFormat = DataFormat;
	ReceiveFraming = Framing;
	ReadBuffer.SetNumUninitialized(SerialReadChunkSize);
	LineBuffer.Reset();
	bIsOpen = true;
	LastError.Empty();

	World->GetTimerManager().SetTimer(PollTimer, this, &ASerialPort::PollReceive, SerialPollInterval, true);
	return true;
#else
	ReportError(TEXT("当前平台不支持 Win64 串口通信 / Serial port is only supported on Win64."));
	return false;
#endif
}

void ASerialPort::CloseSerialPort()
{
	ReleasePort();
}

void ASerialPort::FlushSerialBuffers()
{
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen)
	{
		PurgeComm(static_cast<HANDLE>(SerialHandle), PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);
	}
#endif
	LineBuffer.Reset();
}

bool ASerialPort::IsSerialPortOpen() const
{
	return bIsOpen && SerialHandle != nullptr;
}

FString ASerialPort::GetPortName() const
{
	return CurrentPortName;
}

FString ASerialPort::GetLastSerialError() const
{
	return LastError;
}

/* ================= 发送 ================= */

bool ASerialPort::SendSerial(const FString& Message, EUDPDataFormat DataFormat, bool bAppendNewLine)
{
	if (!IsSerialPortOpen())
	{
		ReportError(TEXT("串口未打开，无法发送 / Serial port is not open; cannot send."));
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

	return SendSerialBytes(Payload);
}

bool ASerialPort::SendSerialBytes(const TArray<uint8>& Data)
{
	if (!IsSerialPortOpen())
	{
		ReportError(TEXT("串口未打开，无法发送 / Serial port is not open; cannot send."));
		return false;
	}

	if (Data.Num() == 0)
	{
		LastError.Empty();
		return true;
	}

#if PLATFORM_WINDOWS
	HANDLE Handle = static_cast<HANDLE>(SerialHandle);
	int32 TotalWritten = 0;

	while (TotalWritten < Data.Num())
	{
		DWORD BytesWritten = 0;
		const DWORD Remaining = static_cast<DWORD>(Data.Num() - TotalWritten);
		if (!WriteFile(Handle, Data.GetData() + TotalWritten, Remaining, &BytesWritten, nullptr))
		{
			const DWORD Err = GetLastError();
			const bool bFatal = IsFatalDisconnectError(Err);
			ReportError(FString::Printf(TEXT("串口 %s 写入失败：%s / Serial write failed on %s: %s"),
				*CurrentPortName, *FormatWin32Error(Err),
				*CurrentPortName, *FormatWin32Error(Err)), bFatal);
			return false;
		}

		if (BytesWritten == 0)
		{
			ReportError(FString::Printf(TEXT("串口 %s 写入超时（已写入 %d/%d 字节） / Serial write timed out on %s (%d/%d bytes written)."),
				*CurrentPortName, TotalWritten, Data.Num(),
				*CurrentPortName, TotalWritten, Data.Num()));
			return false;
		}

		TotalWritten += static_cast<int32>(BytesWritten);
	}

	LastError.Empty();
	return true;
#else
	ReportError(TEXT("当前平台不支持 Win64 串口通信 / Serial port is only supported on Win64."));
	return false;
#endif
}

/* ================= 轮询接收 ================= */

void ASerialPort::PollReceive()
{
#if PLATFORM_WINDOWS
	if (!bIsOpen || !SerialHandle)
	{
		return;
	}

	const uint32 Serial = PortSerial;
	HANDLE Handle = static_cast<HANDLE>(SerialHandle);

	for (int32 ReadIndex = 0; ReadIndex < SerialMaxReadsPerPoll; ++ReadIndex)
	{
		DWORD CommErrors = 0;
		COMSTAT ComStat = {};
		if (!ClearCommError(Handle, &CommErrors, &ComStat))
		{
			const DWORD Err = GetLastError();
			ReportError(FString::Printf(TEXT("串口 %s 状态异常，已自动关闭：%s / Serial port %s lost, closed automatically: %s"),
				*CurrentPortName, *FormatWin32Error(Err),
				*CurrentPortName, *FormatWin32Error(Err)), true);
			return;
		}

		if (ComStat.cbInQue == 0)
		{
			// 驱动缓冲区无数据，直接返回（零拷贝、零 ReadFile 开销）
			return;
		}

		const DWORD ToRead = FMath::Min<DWORD>(ComStat.cbInQue, static_cast<DWORD>(ReadBuffer.Num()));
		DWORD BytesRead = 0;

		if (!ReadFile(Handle, ReadBuffer.GetData(), ToRead, &BytesRead, nullptr))
		{
			const DWORD Err = GetLastError();
			const bool bFatal = IsFatalDisconnectError(Err);
			ReportError(FString::Printf(TEXT("串口 %s 读取失败：%s / Serial read failed on %s: %s"),
				*CurrentPortName, *FormatWin32Error(Err),
				*CurrentPortName, *FormatWin32Error(Err)), bFatal);
			return;
		}

		if (BytesRead == 0)
		{
			return;
		}

		if (ReceiveFraming == ESerialFraming::None)
		{
			DispatchChunk(ReadBuffer.GetData(), static_cast<int32>(BytesRead));
			if (Serial != PortSerial)
			{
				return;
			}
		}
		else
		{
			LineBuffer.Append(ReadBuffer.GetData(), static_cast<int32>(BytesRead));

			// 先切出所有完整行，再统一派发，防止蓝图回调内关闭或重开串口导致缓冲区失效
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
				SuperToolCompat::RemoveLeadingNoShrink(LineBuffer, LineStart);
			}

			if (LineBuffer.Num() > SerialMaxLineBytes)
			{
				LineBuffer.Reset();
				ReportError(TEXT("串口单行数据超过 1 MB 仍未收到换行符，已丢弃 / Serial line exceeded 1 MB without a line feed and was discarded."));
				if (Serial != PortSerial)
				{
					return;
				}
			}

			for (const TArray<uint8>& Line : CompletedLines)
			{
				DispatchChunk(Line.GetData(), Line.Num());
				if (Serial != PortSerial)
				{
					return;
				}
			}
		}

		if (BytesRead < ToRead)
		{
			return;
		}
	}
#endif
}

void ASerialPort::DispatchChunk(const uint8* Data, int32 Num)
{
	const uint32 Serial = PortSerial;

	if (OnSerialBytesReceived.IsBound())
	{
		TArray<uint8> RawCopy;
		if (Data && Num > 0)
		{
			RawCopy.SetNumUninitialized(Num);
			FMemory::Memcpy(RawCopy.GetData(), Data, Num);
		}
		OnSerialBytesReceived.Broadcast(RawCopy);
		if (Serial != PortSerial)
		{
			return;
		}
	}

	if (OnSerialDataReceived.IsBound())
	{
		const FString Message = SuperToolDataFormat::BytesToString(Data, Num, ReceiveFormat);
		OnSerialDataReceived.Broadcast(Message);
	}
}

/* ================= 释放与错误处理 ================= */

void ASerialPort::ReleasePort()
{
	++PortSerial;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PollTimer);
	}
	PollTimer.Invalidate();

#if PLATFORM_WINDOWS
	if (SerialHandle)
	{
		CloseHandle(static_cast<HANDLE>(SerialHandle));
		SerialHandle = nullptr;
	}
#endif

	ReadBuffer.Empty();
	LineBuffer.Empty();
	bIsOpen = false;
}

void ASerialPort::ReportError(const FString& InError, bool bClosePort)
{
	if (bClosePort)
	{
		ReleasePort();
	}

	LastError = InError;
	OnSerialError.Broadcast(InError);
}
