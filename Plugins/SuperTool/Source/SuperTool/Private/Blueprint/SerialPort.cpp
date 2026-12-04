#include "SerialPort.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Core/SuperToolDataFormat.h"
#include "SuperToolCompat.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#pragma warning(push)
#pragma warning(disable: 4668)
#include <Windows.h>
#include <SetupAPI.h>
#include <devguid.h>
#pragma warning(pop)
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

static bool ApplySerialConfig(HANDLE Handle, int32 BaudRate, int32 DataBits, ESerialParity Parity, ESerialStopBits StopBits, ESerialFlowControl FlowControl)
{
	if (!Handle || BaudRate <= 0 || DataBits < 5 || DataBits > 8)
	{
		return false;
	}

	DCB Dcb = {};
	Dcb.DCBlength = sizeof(DCB);
	if (!GetCommState(Handle, &Dcb))
	{
		return false;
	}
	Dcb.BaudRate = static_cast<DWORD>(BaudRate);
	Dcb.ByteSize = static_cast<BYTE>(DataBits);
	Dcb.fBinary = 1;
	Dcb.fParity = (Parity != ESerialParity::None) ? 1 : 0;
	Dcb.fOutxDsrFlow = 0;
	Dcb.fDsrSensitivity = 0;
	Dcb.fDtrControl = DTR_CONTROL_ENABLE;
	Dcb.fOutxCtsFlow = (FlowControl == ESerialFlowControl::Hardware) ? 1 : 0;
	Dcb.fRtsControl = (FlowControl == ESerialFlowControl::Hardware) ? RTS_CONTROL_HANDSHAKE : RTS_CONTROL_ENABLE;
	Dcb.fInX = (FlowControl == ESerialFlowControl::Software) ? 1 : 0;
	Dcb.fOutX = (FlowControl == ESerialFlowControl::Software) ? 1 : 0;
	Dcb.XonChar = 0x11;
	Dcb.XoffChar = 0x13;

	switch (Parity)
	{
	case ESerialParity::Odd: Dcb.Parity = ODDPARITY; break;
	case ESerialParity::Even: Dcb.Parity = EVENPARITY; break;
	case ESerialParity::Mark: Dcb.Parity = MARKPARITY; break;
	case ESerialParity::Space: Dcb.Parity = SPACEPARITY; break;
	default: Dcb.Parity = NOPARITY; break;
	}
	switch (StopBits)
	{
	case ESerialStopBits::OnePointFive: Dcb.StopBits = ONE5STOPBITS; break;
	case ESerialStopBits::Two: Dcb.StopBits = TWOSTOPBITS; break;
	default: Dcb.StopBits = ONESTOPBIT; break;
	}
	return SetCommState(Handle, &Dcb) != 0;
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

TArray<FSerialPortInfo> ASerialPort::GetSerialPortDetails()
{
	TArray<FSerialPortInfo> Result;

#if PLATFORM_WINDOWS
	const TArray<FString> PortNames = GetAvailableSerialPorts();
	for (const FString& PortName : PortNames)
	{
		FSerialPortInfo Info;
		Info.PortName = PortName;
		Result.Add(MoveTemp(Info));
	}

	HDEVINFO DeviceInfoSet = SetupDiGetClassDevsW(&GUID_DEVCLASS_PORTS, nullptr, nullptr, DIGCF_PRESENT);
	if (DeviceInfoSet != INVALID_HANDLE_VALUE)
	{
		for (DWORD Index = 0; ; ++Index)
		{
			SP_DEVINFO_DATA DeviceInfo;
			FMemory::Memzero(DeviceInfo);
			DeviceInfo.cbSize = sizeof(DeviceInfo);
			if (!SetupDiEnumDeviceInfo(DeviceInfoSet, Index, &DeviceInfo))
			{
				break;
			}

			WCHAR FriendlyName[512] = {};
			WCHAR HardwareId[512] = {};
			SetupDiGetDeviceRegistryPropertyW(DeviceInfoSet, &DeviceInfo, SPDRP_FRIENDLYNAME, nullptr,
				reinterpret_cast<PBYTE>(FriendlyName), sizeof(FriendlyName), nullptr);
			SetupDiGetDeviceRegistryPropertyW(DeviceInfoSet, &DeviceInfo, SPDRP_HARDWAREID, nullptr,
				reinterpret_cast<PBYTE>(HardwareId), sizeof(HardwareId), nullptr);

			FString Friendly(FriendlyName);
			FString Hardware(HardwareId);
			int32 ComStart = INDEX_NONE;
			for (int32 CharIndex = 0; CharIndex + 3 < Friendly.Len(); ++CharIndex)
			{
				if (Friendly.Mid(CharIndex, 3).Equals(TEXT("COM"), ESearchCase::IgnoreCase))
				{
					ComStart = CharIndex;
					break;
				}
			}
			if (ComStart == INDEX_NONE)
			{
				continue;
			}

			const int32 CloseParen = Friendly.Find(TEXT(")"), ESearchCase::CaseSensitive, ESearchDir::FromStart, ComStart);
			const FString PortName = (CloseParen != INDEX_NONE)
				? Friendly.Mid(ComStart, CloseParen - ComStart)
				: Friendly.Mid(ComStart);
			for (FSerialPortInfo& Info : Result)
			{
				if (Info.PortName.Equals(PortName, ESearchCase::IgnoreCase))
				{
					Info.Description = Friendly;
					Info.HardwareId = Hardware;
					break;
				}
			}
		}
		SetupDiDestroyDeviceInfoList(DeviceInfoSet);
	}
#endif

	return Result;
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
	return OpenSerialPortInternal(PortName, BaudRate, DataFormat, Framing, DataBits, Parity, StopBits, ESerialFlowControl::None);
}

bool ASerialPort::OpenSerialPortAdvanced(
	const FString& PortName,
	int32 BaudRate,
	EUDPDataFormat DataFormat,
	ESerialFraming Framing,
	int32 DataBits,
	ESerialParity Parity,
	ESerialStopBits StopBits,
	ESerialFlowControl FlowControl)
{
	return OpenSerialPortInternal(PortName, BaudRate, DataFormat, Framing, DataBits, Parity, StopBits, FlowControl);
}

bool ASerialPort::OpenSerialPortInternal(
	const FString& PortName,
	int32 BaudRate,
	EUDPDataFormat DataFormat,
	ESerialFraming Framing,
	int32 DataBits,
	ESerialParity Parity,
	ESerialStopBits StopBits,
	ESerialFlowControl FlowControl)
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
	case ESerialParity::Mark: Dcb.Parity = MARKPARITY; break;
	case ESerialParity::Space: Dcb.Parity = SPACEPARITY; break;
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

	Dcb.fOutxCtsFlow = (FlowControl == ESerialFlowControl::Hardware) ? 1 : 0;
	Dcb.fRtsControl = (FlowControl == ESerialFlowControl::Hardware) ? RTS_CONTROL_HANDSHAKE : RTS_CONTROL_ENABLE;
	Dcb.fInX = (FlowControl == ESerialFlowControl::Software) ? 1 : 0;
	Dcb.fOutX = (FlowControl == ESerialFlowControl::Software) ? 1 : 0;
	Dcb.XonChar = 0x11;
	Dcb.XoffChar = 0x13;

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
	Timeouts.ReadTotalTimeoutConstant = static_cast<DWORD>(RequestTimeoutMilliseconds);
	Timeouts.WriteTotalTimeoutMultiplier = 1;
	Timeouts.WriteTotalTimeoutConstant = static_cast<DWORD>(FMath::Max(50, RequestTimeoutMilliseconds));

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
	CurrentFlowControl = FlowControl;
	CurrentBaudRate = BaudRate;
	CurrentDataBits = DataBits;
	CurrentParity = Parity;
	CurrentStopBits = StopBits;
	ReadBuffer.SetNumUninitialized(SerialReadChunkSize);
	LineBuffer.Reset();
	bIsOpen = true;
	LastError.Empty();

	World->GetTimerManager().SetTimer(PollTimer, this, &ASerialPort::PollReceive, SerialPollInterval, true);
	OnSerialOpened.Broadcast(CurrentPortName);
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

void ASerialPort::FlushSerialInput()
{
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen)
	{
		PurgeComm(static_cast<HANDLE>(SerialHandle), PURGE_RXCLEAR | PURGE_RXABORT);
	}
#endif
	LineBuffer.Reset();
}

void ASerialPort::FlushSerialOutput()
{
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen)
	{
		PurgeComm(static_cast<HANDLE>(SerialHandle), PURGE_TXCLEAR | PURGE_TXABORT);
	}
#endif
}

int32 ASerialPort::GetAvailableSerialBytes()
{
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen)
	{
		DWORD Errors = 0;
		COMSTAT Status = {};
		if (ClearCommError(static_cast<HANDLE>(SerialHandle), &Errors, &Status))
		{
			return static_cast<int32>(FMath::Min<DWORD>(Status.cbInQue, MAX_int32));
		}
	}
#endif
	return 0;
}

bool ASerialPort::ReadSerialBytes(int32 Size, TArray<uint8>& OutData)
{
	OutData.Reset();
	if (Size <= 0 || !IsSerialPortOpen())
	{
		return false;
	}

#if PLATFORM_WINDOWS
	OutData.SetNumUninitialized(Size);
	DWORD BytesRead = 0;
	if (ReadFile(static_cast<HANDLE>(SerialHandle), OutData.GetData(), static_cast<DWORD>(Size), &BytesRead, nullptr))
	{
		OutData.SetNum(static_cast<int32>(BytesRead), true);
		return BytesRead > 0;
	}
	OutData.Reset();
	ReportError(TEXT("读取串口字节失败 / Failed to read serial bytes."));
#endif
	return false;
}

bool ASerialPort::ReadSerialString(int32 Size, bool bUTF8, FString& OutText)
{
	TArray<uint8> Bytes;
	if (!ReadSerialBytes(Size, Bytes))
	{
		OutText.Empty();
		return false;
	}
	OutText = SuperToolDataFormat::BytesToString(Bytes.GetData(), Bytes.Num(), bUTF8 ? EUDPDataFormat::UTF8 : EUDPDataFormat::ANSI);
	return true;
}

bool ASerialPort::ReadSerialLine(int32 MaxLength, const FString& EndOfLine, bool bUTF8, FString& OutText)
{
	OutText.Empty();
	if (MaxLength <= 0 || EndOfLine.IsEmpty() || !IsSerialPortOpen())
	{
		return false;
	}

	MaxLength = FMath::Min(MaxLength, SerialMaxLineBytes);
	FTCHARToUTF8 Delimiter(*EndOfLine);
	if (Delimiter.Length() <= 0) { return false; }
	TArray<uint8> Accumulated;
	const int32 BoundedTimeoutMs = FMath::Clamp(RequestTimeoutMilliseconds, 0, 5000);
	const double Deadline = FPlatformTime::Seconds() + static_cast<double>(BoundedTimeoutMs) / 1000.0;
	while (Accumulated.Num() < MaxLength)
	{
		TArray<uint8> Chunk;
		if (ReadSerialBytes(1, Chunk))
		{
			Accumulated.Append(Chunk);
			if (Accumulated.Num() >= Delimiter.Length()
				&& FMemory::Memcmp(Accumulated.GetData() + Accumulated.Num() - Delimiter.Length(), Delimiter.Get(), Delimiter.Length()) == 0)
			{
				Accumulated.SetNum(Accumulated.Num() - Delimiter.Length());
				OutText = SuperToolDataFormat::BytesToString(Accumulated.GetData(), Accumulated.Num(), bUTF8 ? EUDPDataFormat::UTF8 : EUDPDataFormat::ANSI);
				return true;
			}
		}
		else if (BoundedTimeoutMs <= 0 || FPlatformTime::Seconds() >= Deadline)
		{
			break;
		}
		else
		{
			FPlatformProcess::Sleep(0.001f);
		}
	}
	return false;
}

TArray<FString> ASerialPort::ReadSerialLines(int32 MaxLength, const FString& EndOfLine, bool bUTF8)
{
	TArray<FString> Lines;
	FString Line;
	while (ReadSerialLine(MaxLength, EndOfLine, bUTF8, Line))
	{
		Lines.Add(Line);
		Line.Empty();
		if (GetAvailableSerialBytes() <= 0)
		{
			break;
		}
	}
	return Lines;
}

bool ASerialPort::WaitForSerialData()
{
	if (!IsSerialPortOpen())
	{
		return false;
	}
	const int32 BoundedTimeoutMs = FMath::Clamp(RequestTimeoutMilliseconds, 0, 5000);
	const double Deadline = FPlatformTime::Seconds() + static_cast<double>(BoundedTimeoutMs) / 1000.0;
	while (GetAvailableSerialBytes() <= 0)
	{
		if (BoundedTimeoutMs <= 0 || FPlatformTime::Seconds() >= Deadline)
		{
			return false;
		}
		FPlatformProcess::Sleep(0.001f);
	}
	return true;
}

void ASerialPort::WaitSerialByteTimes(int32 Count)
{
	if (Count <= 0)
	{
		return;
	}
	const int32 Baud = FMath::Max(1, CurrentBaudRate);
	const double Seconds = (static_cast<double>(Count) * 10.0) / static_cast<double>(Baud);
	FPlatformProcess::Sleep(static_cast<float>(Seconds));
}

bool ASerialPort::SendSerialBreak(int32 DurationMilliseconds)
{
#if PLATFORM_WINDOWS
	if (!SerialHandle || !bIsOpen || DurationMilliseconds < 0 || DurationMilliseconds > 10000)
	{
		return false;
	}
	if (!SetCommBreak(static_cast<HANDLE>(SerialHandle)))
	{
		return false;
	}
	FPlatformProcess::Sleep(FMath::Max(0.0f, static_cast<float>(DurationMilliseconds) / 1000.0f));
	return ClearCommBreak(static_cast<HANDLE>(SerialHandle)) != 0;
#else
	return false;
#endif
}

bool ASerialPort::SetSerialBreak(bool bEnabled)
{
#if PLATFORM_WINDOWS
	if (!SerialHandle || !bIsOpen)
	{
		return false;
	}
	return bEnabled ? SetCommBreak(static_cast<HANDLE>(SerialHandle)) != 0 : ClearCommBreak(static_cast<HANDLE>(SerialHandle)) != 0;
#else
	return false;
#endif
}

bool ASerialPort::SetSerialRTS(bool bEnabled)
{
#if PLATFORM_WINDOWS
	return SerialHandle && bIsOpen && EscapeCommFunction(static_cast<HANDLE>(SerialHandle), bEnabled ? SETRTS : CLRRTS) != 0;
#else
	return false;
#endif
}

bool ASerialPort::SetSerialDTR(bool bEnabled)
{
#if PLATFORM_WINDOWS
	return SerialHandle && bIsOpen && EscapeCommFunction(static_cast<HANDLE>(SerialHandle), bEnabled ? SETDTR : CLRDTR) != 0;
#else
	return false;
#endif
}

void ASerialPort::GetSerialLineStates(bool& bCTS, bool& bDSR, bool& bRI, bool& bCD)
{
	bCTS = bDSR = bRI = bCD = false;
#if PLATFORM_WINDOWS
	if (!SerialHandle || !bIsOpen)
	{
		return;
	}
	DWORD Status = 0;
	if (GetCommModemStatus(static_cast<HANDLE>(SerialHandle), &Status))
	{
		bCTS = (Status & MS_CTS_ON) != 0;
		bDSR = (Status & MS_DSR_ON) != 0;
		bRI = (Status & MS_RING_ON) != 0;
		bCD = (Status & MS_RLSD_ON) != 0;
	}
#endif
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

bool ASerialPort::SetSerialPortName(const FString& PortName)
{
#if PLATFORM_WINDOWS
	FString DisplayName;
	FString DevicePath;
	if (!NormalizePortName(PortName, DisplayName, DevicePath))
	{
		ReportError(FString::Printf(TEXT("无效的串口名称：%s / Invalid serial port name: %s"), *PortName, *PortName));
		return false;
	}
	CurrentPortName = DisplayName;
	return true;
#else
	return false;
#endif
}

int32 ASerialPort::GetSerialBaudRate() const
{
	return CurrentBaudRate;
}

bool ASerialPort::SetSerialBaudRate(int32 BaudRate)
{
	if (BaudRate <= 0)
	{
		return false;
	}
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen && !ApplySerialConfig(static_cast<HANDLE>(SerialHandle), BaudRate, CurrentDataBits, CurrentParity, CurrentStopBits, CurrentFlowControl))
	{
		return false;
	}
#endif
	CurrentBaudRate = BaudRate;
	return true;
}

bool ASerialPort::SetSerialDataBits(int32 DataBits)
{
	if (DataBits < 5 || DataBits > 8)
	{
		return false;
	}
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen && !ApplySerialConfig(static_cast<HANDLE>(SerialHandle), CurrentBaudRate, DataBits, CurrentParity, CurrentStopBits, CurrentFlowControl))
	{
		return false;
	}
#endif
	CurrentDataBits = DataBits;
	return true;
}

int32 ASerialPort::GetSerialDataBits() const
{
	return CurrentDataBits;
}

bool ASerialPort::SetSerialParity(ESerialParity Parity)
{
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen && !ApplySerialConfig(static_cast<HANDLE>(SerialHandle), CurrentBaudRate, CurrentDataBits, Parity, CurrentStopBits, CurrentFlowControl))
	{
		return false;
	}
#endif
	CurrentParity = Parity;
	return true;
}

ESerialParity ASerialPort::GetSerialParity() const
{
	return CurrentParity;
}

bool ASerialPort::SetSerialStopBits(ESerialStopBits StopBits)
{
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen && !ApplySerialConfig(static_cast<HANDLE>(SerialHandle), CurrentBaudRate, CurrentDataBits, CurrentParity, StopBits, CurrentFlowControl))
	{
		return false;
	}
#endif
	CurrentStopBits = StopBits;
	return true;
}

ESerialStopBits ASerialPort::GetSerialStopBits() const
{
	return CurrentStopBits;
}

bool ASerialPort::SetSerialFlowControl(ESerialFlowControl FlowControl)
{
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen && !ApplySerialConfig(static_cast<HANDLE>(SerialHandle), CurrentBaudRate, CurrentDataBits, CurrentParity, CurrentStopBits, FlowControl))
	{
		return false;
	}
#endif
	CurrentFlowControl = FlowControl;
	return true;
}

ESerialFlowControl ASerialPort::GetSerialFlowControl() const
{
	return CurrentFlowControl;
}

bool ASerialPort::SetSerialTimeout(int32 TimeoutMilliseconds)
{
	if (TimeoutMilliseconds < 0)
	{
		return false;
	}
	RequestTimeoutMilliseconds = TimeoutMilliseconds;
#if PLATFORM_WINDOWS
	if (SerialHandle && bIsOpen)
	{
		COMMTIMEOUTS Timeouts = {};
		Timeouts.ReadIntervalTimeout = MAXDWORD;
		Timeouts.ReadTotalTimeoutMultiplier = 0;
		Timeouts.ReadTotalTimeoutConstant = static_cast<DWORD>(TimeoutMilliseconds);
		Timeouts.WriteTotalTimeoutMultiplier = 1;
		Timeouts.WriteTotalTimeoutConstant = static_cast<DWORD>(TimeoutMilliseconds);
		return SetCommTimeouts(static_cast<HANDLE>(SerialHandle), &Timeouts) != 0;
	}
#endif
	return true;
}

int32 ASerialPort::GetSerialTimeout() const
{
	return RequestTimeoutMilliseconds;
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
	const FString ClosedPortName = CurrentPortName;
	bIsOpen = false;
	if (!ClosedPortName.IsEmpty())
	{
		OnSerialClosed.Broadcast(ClosedPortName);
	}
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
