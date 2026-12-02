#include "SuperToolSystem.h"
#include "Core/SuperToolPath.h"
#include "SuperToolCompat.h"
#include "Async/Async.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/FileManager.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#ifdef DELETE
#undef DELETE
#endif
#endif

DEFINE_LOG_CATEGORY_STATIC(LogSuperToolSystem, Log, All);

namespace SuperToolCryptoInternal
{
	static FString BytesToLowerHex(const uint8* Data, int32 NumBytes)
	{
		static const TCHAR HexDigits[] = TEXT("0123456789abcdef");
		FString Result;
		Result.Reserve(NumBytes * 2);
		for (int32 i = 0; i < NumBytes; ++i)
		{
			Result.AppendChar(HexDigits[(Data[i] >> 4) & 0x0F]);
			Result.AppendChar(HexDigits[Data[i] & 0x0F]);
		}
		return Result;
	}

	/**
	 * Self-contained FIPS 180-4 SHA-256 implementation (zero OpenSSL/engine-version dependencies).
	 * 独立标准 SHA-256 实现，不依赖 OpenSSL 或特定引擎版本，UE 5.0 ~ 5.9+ 行为完全一致。
	 */
	class FSHA256Context
	{
	public:
		FSHA256Context()
		{
			Reset();
		}

		void Reset()
		{
			State[0] = 0x6a09e667u;
			State[1] = 0xbb67ae85u;
			State[2] = 0x3c6ef372u;
			State[3] = 0xa54ff53au;
			State[4] = 0x510e527fu;
			State[5] = 0x9b05688cu;
			State[6] = 0x1f83d9abu;
			State[7] = 0x5be0cd19u;
			TotalBitLen = 0;
			BufferLen = 0;
		}

		void Update(const uint8* Data, uint64 Length)
		{
			if (!Data || Length == 0)
			{
				return;
			}

			for (uint64 i = 0; i < Length; ++i)
			{
				Buffer[BufferLen++] = Data[i];
				if (BufferLen == 64)
				{
					Transform(Buffer);
					TotalBitLen += 512;
					BufferLen = 0;
				}
			}
		}

		void Final(uint8 OutDigest[32])
		{
			uint32 i = BufferLen;
			if (BufferLen < 56)
			{
				Buffer[i++] = 0x80;
				while (i < 56)
				{
					Buffer[i++] = 0x00;
				}
			}
			else
			{
				Buffer[i++] = 0x80;
				while (i < 64)
				{
					Buffer[i++] = 0x00;
				}
				Transform(Buffer);
				FMemory::Memzero(Buffer, 56);
			}

			TotalBitLen += static_cast<uint64>(BufferLen) * 8;
			Buffer[63] = static_cast<uint8>(TotalBitLen);
			Buffer[62] = static_cast<uint8>(TotalBitLen >> 8);
			Buffer[61] = static_cast<uint8>(TotalBitLen >> 16);
			Buffer[60] = static_cast<uint8>(TotalBitLen >> 24);
			Buffer[59] = static_cast<uint8>(TotalBitLen >> 32);
			Buffer[58] = static_cast<uint8>(TotalBitLen >> 40);
			Buffer[57] = static_cast<uint8>(TotalBitLen >> 48);
			Buffer[56] = static_cast<uint8>(TotalBitLen >> 56);
			Transform(Buffer);

			for (int32 s = 0; s < 8; ++s)
			{
				OutDigest[s * 4 + 0] = static_cast<uint8>((State[s] >> 24) & 0xFF);
				OutDigest[s * 4 + 1] = static_cast<uint8>((State[s] >> 16) & 0xFF);
				OutDigest[s * 4 + 2] = static_cast<uint8>((State[s] >> 8) & 0xFF);
				OutDigest[s * 4 + 3] = static_cast<uint8>(State[s] & 0xFF);
			}
		}

	private:
		static FORCEINLINE uint32 RotRight(uint32 X, uint32 N)
		{
			return (X >> N) | (X << (32 - N));
		}

		void Transform(const uint8 Block[64])
		{
			static const uint32 K[64] = {
				0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
				0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
				0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
				0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
				0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
				0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
				0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
				0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
			};

			uint32 W[64];
			for (int32 i = 0; i < 16; ++i)
			{
				W[i] = (static_cast<uint32>(Block[i * 4 + 0]) << 24)
					| (static_cast<uint32>(Block[i * 4 + 1]) << 16)
					| (static_cast<uint32>(Block[i * 4 + 2]) << 8)
					| (static_cast<uint32>(Block[i * 4 + 3]));
			}
			for (int32 i = 16; i < 64; ++i)
			{
				const uint32 S0 = RotRight(W[i - 15], 7) ^ RotRight(W[i - 15], 18) ^ (W[i - 15] >> 3);
				const uint32 S1 = RotRight(W[i - 2], 17) ^ RotRight(W[i - 2], 19) ^ (W[i - 2] >> 10);
				W[i] = W[i - 16] + S0 + W[i - 7] + S1;
			}

			uint32 A = State[0];
			uint32 B = State[1];
			uint32 C = State[2];
			uint32 D = State[3];
			uint32 E = State[4];
			uint32 F = State[5];
			uint32 G = State[6];
			uint32 H = State[7];

			for (int32 i = 0; i < 64; ++i)
			{
				const uint32 S1 = RotRight(E, 6) ^ RotRight(E, 11) ^ RotRight(E, 25);
				const uint32 Ch = (E & F) ^ ((~E) & G);
				const uint32 Temp1 = H + S1 + Ch + K[i] + W[i];
				const uint32 S0 = RotRight(A, 2) ^ RotRight(A, 13) ^ RotRight(A, 22);
				const uint32 Maj = (A & B) ^ (A & C) ^ (B & C);
				const uint32 Temp2 = S0 + Maj;

				H = G;
				G = F;
				F = E;
				E = D + Temp1;
				D = C;
				C = B;
				B = A;
				A = Temp1 + Temp2;
			}

			State[0] += A;
			State[1] += B;
			State[2] += C;
			State[3] += D;
			State[4] += E;
			State[5] += F;
			State[6] += G;
			State[7] += H;
		}

		uint32 State[8];
		uint64 TotalBitLen;
		uint8 Buffer[64];
		uint32 BufferLen;
	};
}

void USystemTool::CopyTextToClipboard(const FString& Text)
{
	FPlatformApplicationMisc::ClipboardCopy(*Text);
}

FString USystemTool::PasteTextFromClipboard()
{
	FString Result;
	FPlatformApplicationMisc::ClipboardPaste(Result);
	return Result;
}

bool USystemTool::LaunchExternalProcess(const FString& ExecutablePath, const FString& Arguments, bool bHidden, int32& OutProcessId)
{
	OutProcessId = 0;

	const FString TrimmedExe = ExecutablePath.TrimStartAndEnd();
	if (TrimmedExe.IsEmpty())
	{
		return false;
	}

	uint32 ProcessId = 0;
	FProcHandle Handle = FPlatformProcess::CreateProc(
		*TrimmedExe,
		*Arguments,
		true,     // bLaunchDetached
		bHidden,  // bLaunchHidden
		bHidden,  // bLaunchReallyHidden
		&ProcessId,
		0,
		nullptr,
		nullptr
	);

	if (!Handle.IsValid())
	{
		UE_LOG(LogSuperToolSystem, Warning, TEXT("启动外部进程失败: %s / Failed to launch process: %s"), *TrimmedExe, *TrimmedExe);
		return false;
	}

	OutProcessId = static_cast<int32>(ProcessId);
	FPlatformProcess::CloseProc(Handle);
	return true;
}

bool USystemTool::OpenURLInBrowser(const FString& URL)
{
	const FString Trimmed = URL.TrimStartAndEnd();
	if (!Trimmed.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase)
		&& !Trimmed.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase))
	{
		UE_LOG(LogSuperToolSystem, Warning, TEXT("非法网页 URL（仅允许 http:// 或 https://）: %s"), *Trimmed);
		return false;
	}

	FString Error;
	FPlatformProcess::LaunchURL(*Trimmed, nullptr, &Error);
	if (!Error.IsEmpty())
	{
		UE_LOG(LogSuperToolSystem, Warning, TEXT("打开浏览器失败: %s"), *Error);
		return false;
	}
	return true;
}

bool USystemTool::OpenFolderInExplorer(const FString& FolderPath)
{
	FString Path = FolderPath.TrimStartAndEnd();
	if (Path.IsEmpty())
	{
		Path = GetProjectOrLaunchDirectory();
	}
	else if (FPaths::IsRelative(Path))
	{
		Path = FPaths::Combine(GetProjectOrLaunchDirectory(), Path);
	}

	FPaths::NormalizeDirectoryName(Path);
	if (!IFileManager::Get().DirectoryExists(*Path))
	{
		UE_LOG(LogSuperToolSystem, Warning, TEXT("目录不存在: %s / Directory does not exist: %s"), *Path, *Path);
		return false;
	}

	FPlatformProcess::ExploreFolder(*Path);
	return true;
}

FString USystemTool::GetCommandLineArgumentValue(const FString& Key, const FString& DefaultValue, bool& bFound)
{
	bFound = false;
	FString CleanKey = Key.TrimStartAndEnd();
	while (CleanKey.StartsWith(TEXT("-")))
	{
		CleanKey.RightChopInline(1);
	}
	if (CleanKey.EndsWith(TEXT("=")))
	{
		CleanKey.LeftChopInline(1);
	}
	if (CleanKey.IsEmpty())
	{
		return DefaultValue;
	}

	const FString MatchToken = FString::Printf(TEXT("-%s="), *CleanKey);
	FString Value;
	if (FParse::Value(FCommandLine::Get(), *MatchToken, Value))
	{
		bFound = true;
		return Value;
	}

	return DefaultValue;
}

bool USystemTool::HasCommandLineFlag(const FString& Flag)
{
	FString CleanFlag = Flag.TrimStartAndEnd();
	while (CleanFlag.StartsWith(TEXT("-")))
	{
		CleanFlag.RightChopInline(1);
	}
	if (CleanFlag.IsEmpty())
	{
		return false;
	}

	return FParse::Param(FCommandLine::Get(), *CleanFlag);
}

FString USystemTool::GetSystemEnvironmentVariable(const FString& VariableName)
{
	const FString Trimmed = VariableName.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return FString();
	}

	return FPlatformMisc::GetEnvironmentVariable(*Trimmed);
}

int64 USystemTool::GetUnixTimestampSeconds()
{
	return FDateTime::UtcNow().ToUnixTimestamp();
}

int64 USystemTool::GetUnixTimestampMilliseconds()
{
	const FDateTime Now = FDateTime::UtcNow();
	const int64 Seconds = Now.ToUnixTimestamp();
	return Seconds * 1000LL + static_cast<int64>(Now.GetMillisecond());
}

FString USystemTool::GetFormattedLocalTime(const FString& Format)
{
	const FString EffectiveFormat = Format.IsEmpty() ? TEXT("%Y-%m-%d %H:%M:%S") : Format;
	return FDateTime::Now().ToString(*EffectiveFormat);
}

FString USystemTool::GetMachineName()
{
	return FPlatformProcess::ComputerName();
}

FString USystemTool::GetProjectOrLaunchDirectory()
{
	return SuperToolPath::GetRuntimeDirectory();
}

FString USystemTool::Base64Encode(const FString& PlainText)
{
	FTCHARToUTF8 Utf8(*PlainText);
	return FBase64::Encode(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}

FString USystemTool::Base64Decode(const FString& Base64Text, bool& bSuccess)
{
	bSuccess = false;
	const FString Trimmed = Base64Text.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		bSuccess = true;
		return FString();
	}

	TArray<uint8> Bytes;
	if (!FBase64::Decode(Trimmed, Bytes))
	{
		return FString();
	}

	bSuccess = true;
	if (Bytes.Num() == 0)
	{
		return FString();
	}

	FUTF8ToTCHAR Convert(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
	return FString(Convert.Length(), Convert.Get());
}

FString USystemTool::ComputeMD5(const FString& Input)
{
	FTCHARToUTF8 Utf8(*Input);
	FMD5 Md5;
	if (Utf8.Length() > 0)
	{
		Md5.Update(reinterpret_cast<const uint8*>(Utf8.Get()), static_cast<uint64>(Utf8.Length()));
	}

	uint8 Digest[16];
	Md5.Final(Digest);
	return SuperToolCryptoInternal::BytesToLowerHex(Digest, 16);
}

FString USystemTool::ComputeFileMD5(const FString& FilePath, bool& bSuccess)
{
	bSuccess = false;
	FString Path = FilePath.TrimStartAndEnd();
	if (Path.IsEmpty())
	{
		return FString();
	}

	if (FPaths::IsRelative(Path))
	{
		Path = FPaths::Combine(GetProjectOrLaunchDirectory(), Path);
	}
	FPaths::NormalizeFilename(Path);

	TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path));
	if (!Reader.IsValid())
	{
		return FString();
	}

	FMD5 Md5;
	TArray<uint8> Chunk;
	constexpr int64 ChunkSize = 64 * 1024;
	Chunk.SetNumUninitialized(static_cast<int32>(ChunkSize));

	const int64 TotalSize = Reader->TotalSize();
	int64 Remaining = TotalSize;
	while (Remaining > 0)
	{
		const int64 ToRead = FMath::Min(Remaining, ChunkSize);
		Reader->Serialize(Chunk.GetData(), ToRead);
		if (Reader->IsError())
		{
			return FString();
		}
		Md5.Update(Chunk.GetData(), static_cast<uint64>(ToRead));
		Remaining -= ToRead;
	}

	uint8 Digest[16];
	Md5.Final(Digest);
	bSuccess = true;
	return SuperToolCryptoInternal::BytesToLowerHex(Digest, 16);
}

FString USystemTool::ComputeSHA256(const FString& Input)
{
	FTCHARToUTF8 Utf8(*Input);
	SuperToolCryptoInternal::FSHA256Context Ctx;
	if (Utf8.Length() > 0)
	{
		Ctx.Update(reinterpret_cast<const uint8*>(Utf8.Get()), static_cast<uint64>(Utf8.Length()));
	}

	uint8 Digest[32];
	Ctx.Final(Digest);
	return SuperToolCryptoInternal::BytesToLowerHex(Digest, 32);
}

FString USystemTool::ComputeHMACSHA256(const FString& Key, const FString& Message)
{
	FTCHARToUTF8 KeyUtf8(*Key);
	FTCHARToUTF8 MsgUtf8(*Message);

	constexpr int32 BlockSize = 64;
	uint8 KeyBlock[BlockSize];
	FMemory::Memzero(KeyBlock, BlockSize);

	if (KeyUtf8.Length() > BlockSize)
	{
		SuperToolCryptoInternal::FSHA256Context KeyCtx;
		KeyCtx.Update(reinterpret_cast<const uint8*>(KeyUtf8.Get()), static_cast<uint64>(KeyUtf8.Length()));
		KeyCtx.Final(KeyBlock);
	}
	else if (KeyUtf8.Length() > 0)
	{
		FMemory::Memcpy(KeyBlock, KeyUtf8.Get(), KeyUtf8.Length());
	}

	uint8 InnerPad[BlockSize];
	uint8 OuterPad[BlockSize];
	for (int32 i = 0; i < BlockSize; ++i)
	{
		InnerPad[i] = KeyBlock[i] ^ 0x36u;
		OuterPad[i] = KeyBlock[i] ^ 0x5cu;
	}

	uint8 InnerDigest[32];
	SuperToolCryptoInternal::FSHA256Context InnerCtx;
	InnerCtx.Update(InnerPad, BlockSize);
	if (MsgUtf8.Length() > 0)
	{
		InnerCtx.Update(reinterpret_cast<const uint8*>(MsgUtf8.Get()), static_cast<uint64>(MsgUtf8.Length()));
	}
	InnerCtx.Final(InnerDigest);

	uint8 FinalDigest[32];
	SuperToolCryptoInternal::FSHA256Context OuterCtx;
	OuterCtx.Update(OuterPad, BlockSize);
	OuterCtx.Update(InnerDigest, 32);
	OuterCtx.Final(FinalDigest);

	return SuperToolCryptoInternal::BytesToLowerHex(FinalDigest, 32);
}

FString USystemTool::URLEncode(const FString& Input)
{
	return FGenericPlatformHttp::UrlEncode(Input);
}

FString USystemTool::URLDecode(const FString& Input)
{
	return FGenericPlatformHttp::UrlDecode(Input);
}

TArray<FString> USystemTool::GetLocalIPAddresses(bool bIncludeLoopback)
{
	TArray<FString> Result;
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS)
	{
		return Result;
	}

	TArray<TSharedPtr<FInternetAddr>> AdapterAddresses;
	if (!SS->GetLocalAdapterAddresses(AdapterAddresses))
	{
		return Result;
	}

	for (const TSharedPtr<FInternetAddr>& Addr : AdapterAddresses)
	{
		if (!Addr.IsValid() || Addr->GetProtocolType() != FNetworkProtocolTypes::IPv4)
		{
			continue;
		}

		const FString IpStr = Addr->ToString(false);
		if (IpStr.IsEmpty() || IpStr == TEXT("0.0.0.0"))
		{
			continue;
		}

		if (!bIncludeLoopback && IpStr.StartsWith(TEXT("127.")))
		{
			continue;
		}

		Result.AddUnique(IpStr);
	}

	return Result;
}

bool USystemTool::IsProcessRunning(int32 ProcessId)
{
	if (ProcessId <= 0)
	{
		return false;
	}

	return FPlatformProcess::IsApplicationRunning(static_cast<uint32>(ProcessId));
}

bool USystemTool::KillProcess(int32 ProcessId, bool bKillTree)
{
	if (ProcessId <= 0)
	{
		return false;
	}

	FProcHandle Handle = FPlatformProcess::OpenProcess(static_cast<uint32>(ProcessId));
	if (!Handle.IsValid())
	{
		return false;
	}

	FPlatformProcess::TerminateProc(Handle, bKillTree);
	FPlatformProcess::CloseProc(Handle);
	return true;
}

bool USystemTool::IsAnotherInstanceRunning(const FString& UniqueAppName)
{
#if PLATFORM_WINDOWS
	const FString CleanName = UniqueAppName.TrimStartAndEnd();
	if (CleanName.IsEmpty())
	{
		return false;
	}

	static FCriticalSection MutexMapLock;
	static TMap<FString, HANDLE> OwnedMutexes;

	FScopeLock Lock(&MutexMapLock);
	if (OwnedMutexes.Contains(CleanName))
	{
		// 当前进程已持有该锁，说明不是“另一个”实例
		return false;
	}

	const FString MutexName = FString::Printf(TEXT("Local\\SuperTool_SingleInstance_%s"), *CleanName);
	HANDLE MutexHandle = ::CreateMutexW(nullptr, 0, *MutexName);
	if (!MutexHandle)
	{
		return false;
	}

	if (::GetLastError() == ERROR_ALREADY_EXISTS)
	{
		::CloseHandle(MutexHandle);
		return true;
	}

	OwnedMutexes.Add(CleanName, MutexHandle);
	return false;
#else
	return false;
#endif
}

// ============================================================================
// UExecuteCommandAsyncAction
// ============================================================================

UExecuteCommandAsyncAction* UExecuteCommandAsyncAction::ExecuteCommandAsync(
	UObject* WorldContextObject,
	const FString& ExecutablePath,
	const FString& Arguments,
	const FString& WorkingDirectory,
	bool bHidden,
	float TimeoutSeconds)
{
	UExecuteCommandAsyncAction* Action = NewObject<UExecuteCommandAsyncAction>();
	Action->CachedWorldContext = WorldContextObject;
	Action->TargetExecutable = ExecutablePath.TrimStartAndEnd();
	Action->TargetArguments = Arguments;
	Action->TargetWorkingDir = WorkingDirectory.TrimStartAndEnd();
	Action->bLaunchHidden = bHidden;
	Action->CommandTimeoutSeconds = TimeoutSeconds;
	return Action;
}

void UExecuteCommandAsyncAction::Activate()
{
	if (CachedWorldContext.IsValid())
	{
		RegisterWithGameInstance(CachedWorldContext.Get());
	}

	if (TargetExecutable.IsEmpty())
	{
		OnFailed.Broadcast(TEXT("可执行程序路径为空 / Executable path is empty."));
		OnResult.Broadcast(FSuperToolAsyncResult::Failure(TEXT("可执行程序路径为空 / Executable path is empty.")));
		SetReadyToDestroy();
		return;
	}

	const FString Exe = TargetExecutable;
	const FString Args = TargetArguments;
	FString WorkDir = TargetWorkingDir;
	if (!WorkDir.IsEmpty() && FPaths::IsRelative(WorkDir))
	{
		WorkDir = FPaths::Combine(USystemTool::GetProjectOrLaunchDirectory(), WorkDir);
		FPaths::NormalizeDirectoryName(WorkDir);
	}

	const bool bHidden = bLaunchHidden;
	const float Timeout = CommandTimeoutSeconds;
	TWeakObjectPtr<UExecuteCommandAsyncAction> WeakSelf(this);

	Async(EAsyncExecution::ThreadPool, [WeakSelf, Exe, Args, WorkDir, bHidden, Timeout]()
	{
		void* ReadPipeOut = nullptr;
		void* WritePipeOut = nullptr;
		if (!FPlatformProcess::CreatePipe(ReadPipeOut, WritePipeOut))
		{
			AsyncTask(ENamedThreads::GameThread, [WeakSelf]()
			{
				if (UExecuteCommandAsyncAction* Self = WeakSelf.Get())
				{
					Self->OnFailed.Broadcast(TEXT("创建标准输出管道失败 / Failed to create stdout pipe."));
					Self->OnResult.Broadcast(FSuperToolAsyncResult::Failure(TEXT("创建标准输出管道失败 / Failed to create stdout pipe.")));
					Self->SetReadyToDestroy();
				}
			});
			return;
		}

		void* ReadPipeErr = nullptr;
		void* WritePipeErr = nullptr;
#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 1, 0)
		const bool bHasErrPipe = FPlatformProcess::CreatePipe(ReadPipeErr, WritePipeErr);
#else
		const bool bHasErrPipe = false;
#endif

		const TCHAR* OptionalWorkDir = WorkDir.IsEmpty() ? nullptr : *WorkDir;
		uint32 ProcessId = 0;

#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 1, 0)
		FProcHandle ProcHandle = FPlatformProcess::CreateProc(
			*Exe,
			*Args,
			false,
			bHidden,
			bHidden,
			&ProcessId,
			0,
			OptionalWorkDir,
			WritePipeOut,
			nullptr,
			bHasErrPipe ? WritePipeErr : nullptr
		);
#else
		FProcHandle ProcHandle = FPlatformProcess::CreateProc(
			*Exe,
			*Args,
			false,
			bHidden,
			bHidden,
			&ProcessId,
			0,
			OptionalWorkDir,
			WritePipeOut,
			nullptr
		);
#endif

		if (!ProcHandle.IsValid())
		{
			FPlatformProcess::ClosePipe(ReadPipeOut, WritePipeOut);
			if (bHasErrPipe)
			{
				FPlatformProcess::ClosePipe(ReadPipeErr, WritePipeErr);
			}

			AsyncTask(ENamedThreads::GameThread, [WeakSelf, Exe]()
			{
				if (UExecuteCommandAsyncAction* Self = WeakSelf.Get())
				{
					const FString Error = FString::Printf(
						TEXT("启动外部命令失败: %s / Failed to launch command: %s"), *Exe, *Exe);
					Self->OnFailed.Broadcast(Error);
					Self->OnResult.Broadcast(FSuperToolAsyncResult::Failure(Error));
					Self->SetReadyToDestroy();
				}
			});
			return;
		}

		FString CapturedOut;
		FString CapturedErr;
		static constexpr int32 MaxCapturedOutputChars = 4 * 1024 * 1024;
		bool bOutTruncated = false;
		bool bErrTruncated = false;
		auto AppendLimited = [](FString& Target, FString&& Chunk, bool& bTruncated)
		{
			if (bTruncated || Chunk.IsEmpty())
			{
				return;
			}
			if (Target.Len() + Chunk.Len() > MaxCapturedOutputChars)
			{
				const int32 Remaining = FMath::Max(0, MaxCapturedOutputChars - Target.Len());
				if (Remaining > 0)
				{
					Target.Append(Chunk.Left(Remaining));
				}
				Target.Append(TEXT("\n...[Output truncated: exceeded 4MB limit]"));
				bTruncated = true;
			}
			else
			{
				Target.Append(MoveTemp(Chunk));
			}
		};

		const double StartTime = FPlatformTime::Seconds();
		bool bTimedOut = false;

		while (FPlatformProcess::IsProcRunning(ProcHandle))
		{
			AppendLimited(CapturedOut, FPlatformProcess::ReadPipe(ReadPipeOut), bOutTruncated);
			if (bHasErrPipe)
			{
				AppendLimited(CapturedErr, FPlatformProcess::ReadPipe(ReadPipeErr), bErrTruncated);
			}

			if (!WeakSelf.IsValid())
			{
				FPlatformProcess::TerminateProc(ProcHandle, true);
				break;
			}

			if (Timeout > 0.0f && (FPlatformTime::Seconds() - StartTime) > static_cast<double>(Timeout))
			{
				bTimedOut = true;
				FPlatformProcess::TerminateProc(ProcHandle, true);
				break;
			}

			FPlatformProcess::Sleep(0.01f);
		}

		// 进程退出后再排空管道剩余输出
		AppendLimited(CapturedOut, FPlatformProcess::ReadPipe(ReadPipeOut), bOutTruncated);
		if (bHasErrPipe)
		{
			AppendLimited(CapturedErr, FPlatformProcess::ReadPipe(ReadPipeErr), bErrTruncated);
		}

		int32 ExitCode = -1;
		if (!bTimedOut)
		{
			FPlatformProcess::GetProcReturnCode(ProcHandle, &ExitCode);
		}

		FPlatformProcess::CloseProc(ProcHandle);
		FPlatformProcess::ClosePipe(ReadPipeOut, WritePipeOut);
		if (bHasErrPipe)
		{
			FPlatformProcess::ClosePipe(ReadPipeErr, WritePipeErr);
		}

		AsyncTask(ENamedThreads::GameThread, [WeakSelf, bTimedOut, Timeout, ExitCode, OutText = MoveTemp(CapturedOut), ErrText = MoveTemp(CapturedErr)]()
		{
			UExecuteCommandAsyncAction* Self = WeakSelf.Get();
			if (!Self)
			{
				return;
			}

			if (bTimedOut)
			{
				const FString Error = FString::Printf(
					TEXT("命令执行超时（超过 %.1f 秒）并已终止 / Command timed out after %.1f seconds and was terminated."),
					Timeout, Timeout);
				Self->OnFailed.Broadcast(Error);
				Self->OnResult.Broadcast(FSuperToolAsyncResult::Failure(Error, 0, ESuperToolAsyncStatus::TimedOut));
			}
			else
			{
				Self->OnCompleted.Broadcast(ExitCode, OutText, ErrText);
				Self->OnResult.Broadcast(FSuperToolAsyncResult::Success(ExitCode));
			}

			Self->SetReadyToDestroy();
		});
	});
}
