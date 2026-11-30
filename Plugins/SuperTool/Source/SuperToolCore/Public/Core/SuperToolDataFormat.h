#pragma once

#include "CoreMinimal.h"
#include "Core/SuperToolCoreTypes.h"

/**
 * Shared byte/string conversion used by UDP and TCP.
 * UDP 与 TCP 共用的字节 / 字符串工具。它不依赖蓝图类型，可被未来
 * 的 Verse/runtime 适配层复用。
 */
namespace SuperToolDataFormat
{
	/**
	 * 严格解析 HEX 字符串，支持 "01 0A FF" 与 "010AFF"。空串视为零字节。
	 * Strictly parse a HEX string. Accepts "01 0A FF" and "010AFF". Empty input yields zero bytes.
	 */
	inline bool ParseHexString(const FString& InString, TArray<uint8>& OutData, FString& OutError)
	{
		OutData.Reset();
		OutError.Reset();

		TArray<TCHAR> Digits;
		Digits.Reserve(InString.Len());

		for (const TCHAR Char : InString)
		{
			if (!FChar::IsWhitespace(Char))
			{
				Digits.Add(Char);
			}
		}

		if (Digits.Num() == 0)
		{
			return true;
		}

		if ((Digits.Num() % 2) != 0)
		{
			OutError = FString::Printf(TEXT("HEX 位数必须为偶数，当前为 %d / HEX string must contain an even number of digits (got %d)."), Digits.Num(), Digits.Num());
			return false;
		}

		auto HexValue = [](TCHAR Char, uint8& OutValue) -> bool
		{
			if (Char >= '0' && Char <= '9') { OutValue = static_cast<uint8>(Char - '0'); return true; }
			if (Char >= 'a' && Char <= 'f') { OutValue = static_cast<uint8>(Char - 'a' + 10); return true; }
			if (Char >= 'A' && Char <= 'F') { OutValue = static_cast<uint8>(Char - 'A' + 10); return true; }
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

	/** 字节转字符串。Convert bytes to a string. */
	template <typename TFormat>
	inline FString BytesToString(const uint8* Data, int32 Num, TFormat Format)
	{
		if (!Data || Num <= 0)
		{
			return FString();
		}

		switch (static_cast<ESuperToolDataFormat>(static_cast<uint8>(Format)))
		{
		case ESuperToolDataFormat::UTF8:
		{
			FUTF8ToTCHAR Convert(reinterpret_cast<const ANSICHAR*>(Data), Num);
			return FString(Convert.Length(), Convert.Get());
		}

		case ESuperToolDataFormat::ANSI:
		case ESuperToolDataFormat::ASCII:
		{
			// 按长度转换，并与 4.5.x 一致在第一个 '\0' 处截断
			const auto Convert = StringCast<TCHAR>(reinterpret_cast<const ANSICHAR*>(Data), Num);
			return FString(Convert.Get());
		}

		case ESuperToolDataFormat::HEX:
		{
			// 预分配一次，避免逐字节 Printf 带来的反复分配
			static const TCHAR HexDigits[] = TEXT("0123456789ABCDEF");
			FString Hex;
			Hex.Reserve(Num * 3);
			for (int32 Index = 0; Index < Num; ++Index)
			{
				if (Index > 0)
				{
					Hex.AppendChar(TEXT(' '));
				}
				Hex.AppendChar(HexDigits[Data[Index] >> 4]);
				Hex.AppendChar(HexDigits[Data[Index] & 0x0F]);
			}
			return Hex;
		}
		}

		return FString();
	}

	/** 字符串转字节（追加到 OutData），失败时输出错误。Convert a string to bytes (appended to OutData). */
	template <typename TFormat>
	inline bool StringToBytes(const FString& InString, TFormat Format, TArray<uint8>& OutData, FString& OutError)
	{
		OutError.Reset();

		switch (static_cast<ESuperToolDataFormat>(static_cast<uint8>(Format)))
		{
		case ESuperToolDataFormat::UTF8:
		{
			FTCHARToUTF8 Convert(*InString);
			OutData.Append(reinterpret_cast<const uint8*>(Convert.Get()), Convert.Length());
			return true;
		}

		case ESuperToolDataFormat::ANSI:
		case ESuperToolDataFormat::ASCII:
		{
			const auto Convert = StringCast<ANSICHAR>(*InString);
			OutData.Append(reinterpret_cast<const uint8*>(Convert.Get()), Convert.Length());
			return true;
		}

		case ESuperToolDataFormat::HEX:
		{
			TArray<uint8> Parsed;
			if (!ParseHexString(InString, Parsed, OutError))
			{
				return false;
			}
			OutData.Append(Parsed);
			return true;
		}
		}

		OutError = TEXT("未知的数据格式 / Unknown data format.");
		return false;
	}
}
