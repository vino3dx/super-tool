#include "SuperToolQR.h"
#include "TextureResource.h"

namespace SuperToolQRImpl
{
	// ECC codewords per block for [ECCLevel][Version 1..40] (0=L, 1=M, 2=Q, 3=H)
	static const int8 ECC_CODEWORDS_PER_BLOCK[4][41] = {
		{ -1, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28, 28, 28, 30, 30, 26, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30 },
		{ -1, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26, 26, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28 },
		{ -1, 13, 22, 18, 26, 18, 24, 18, 22, 20, 24, 28, 26, 24, 20, 30, 24, 28, 28, 26, 30, 28, 30, 30, 30, 30, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30 },
		{ -1, 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24, 30, 28, 28, 26, 28, 30, 24, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30 },
	};

	// Number of error correction blocks for [ECCLevel][Version 1..40]
	static const int8 NUM_ERROR_CORRECTION_BLOCKS[4][41] = {
		{ -1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8, 8, 9, 9, 10, 12, 12, 12, 13, 14, 15, 16, 17, 18, 19, 19, 20, 21, 22, 24, 25 },
		{ -1, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49 },
		{ -1, 1, 1, 2, 2, 4, 4, 6, 6, 8, 8, 8, 10, 12, 16, 12, 17, 16, 18, 21, 20, 23, 23, 25, 27, 29, 34, 34, 35, 38, 40, 43, 45, 48, 51, 53, 56, 59, 62, 65, 68 },
		{ -1, 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25, 25, 34, 30, 32, 35, 37, 40, 42, 45, 48, 51, 54, 57, 60, 63, 66, 70, 74, 77, 81 },
	};

	// Format bits for ECC level (L=1, M=0, Q=3, H=2)
	static const int32 ECC_FORMAT_BITS[4] = { 1, 0, 3, 2 };

	static int32 GetNumRawDataModules(int32 Version)
	{
		int32 Result = (16 * Version + 128) * Version + 64;
		if (Version >= 2)
		{
			const int32 NumAlign = Version / 7 + 2;
			Result -= (25 * NumAlign - 10) * NumAlign - 55;
			if (Version >= 7)
			{
				Result -= 36;
			}
		}
		return Result;
	}

	static int32 GetNumDataCodewords(int32 Version, int32 EccLevel)
	{
		return GetNumRawDataModules(Version) / 8 - ECC_CODEWORDS_PER_BLOCK[EccLevel][Version] * NUM_ERROR_CORRECTION_BLOCKS[EccLevel][Version];
	}

	static uint8 ReedSolomonMultiply(uint8 X, uint8 Y)
	{
		int32 Z = 0;
		for (int32 I = 7; I >= 0; --I)
		{
			Z = (Z << 1) ^ ((Z >> 7) * 0x11D);
			Z ^= ((Y >> I) & 1) * X;
		}
		return static_cast<uint8>(Z);
	}

	static TArray<uint8> ReedSolomonComputeDivisor(int32 Degree)
	{
		TArray<uint8> Result;
		Result.SetNumZeroed(Degree);
		Result[Degree - 1] = 1;

		uint8 Root = 1;
		for (int32 I = 0; I < Degree; ++I)
		{
			for (int32 J = 0; J < Degree; ++J)
			{
				Result[J] = ReedSolomonMultiply(Result[J], Root);
				if (J + 1 < Degree)
				{
					Result[J] ^= Result[J + 1];
				}
			}
			Root = ReedSolomonMultiply(Root, 0x02);
		}
		return Result;
	}

	static TArray<uint8> ReedSolomonComputeRemainder(const uint8* Data, int32 DataLen, const TArray<uint8>& Divisor)
	{
		TArray<uint8> Result;
		Result.SetNumZeroed(Divisor.Num());

		for (int32 I = 0; I < DataLen; ++I)
		{
			const uint8 Factor = Data[I] ^ Result[0];
			if (Result.Num() > 1)
			{
				FMemory::Memmove(Result.GetData(), Result.GetData() + 1, Result.Num() - 1);
			}
			Result[Result.Num() - 1] = 0;
			for (int32 J = 0; J < Divisor.Num(); ++J)
			{
				Result[J] ^= ReedSolomonMultiply(Divisor[J], Factor);
			}
		}
		return Result;
	}

	static TArray<int32> GetAlignmentPatternPositions(int32 Version)
	{
		TArray<int32> Result;
		if (Version == 1)
		{
			return Result;
		}
		const int32 NumAlign = Version / 7 + 2;
		const int32 Step = (Version == 32) ? 26 : ((Version * 4 + NumAlign * 2 + 1) / (NumAlign * 2 - 2) * 2);
		Result.SetNumUninitialized(NumAlign);
		Result[0] = 6;
		for (int32 I = NumAlign - 1, Pos = Version * 4 + 10; I >= 1; --I, Pos -= Step)
		{
			Result[I] = Pos;
		}
		return Result;
	}

	struct FQRGrid
	{
		int32 Version = 1;
		int32 Size = 21;
		TArray<uint8> Modules;    // 0 or 1
		TArray<uint8> IsFunction; // 0 or 1

		explicit FQRGrid(int32 InVersion)
			: Version(InVersion)
			, Size(InVersion * 4 + 17)
		{
			Modules.SetNumZeroed(Size * Size);
			IsFunction.SetNumZeroed(Size * Size);
		}

		bool GetModule(int32 X, int32 Y) const
		{
			return X >= 0 && X < Size && Y >= 0 && Y < Size && Modules[Y * Size + X] != 0;
		}

		void SetFunctionModule(int32 X, int32 Y, bool bDark)
		{
			Modules[Y * Size + X] = bDark ? 1 : 0;
			IsFunction[Y * Size + X] = 1;
		}

		void DrawFinderPattern(int32 CX, int32 CY)
		{
			for (int32 DY = -4; DY <= 4; ++DY)
			{
				for (int32 DX = -4; DX <= 4; ++DX)
				{
					const int32 Dist = FMath::Max(FMath::Abs(DX), FMath::Abs(DY));
					const int32 XX = CX + DX;
					const int32 YY = CY + DY;
					if (XX >= 0 && XX < Size && YY >= 0 && YY < Size)
					{
						SetFunctionModule(XX, YY, Dist != 2 && Dist != 4);
					}
				}
			}
		}

		void DrawAlignmentPattern(int32 CX, int32 CY)
		{
			for (int32 DY = -2; DY <= 2; ++DY)
			{
				for (int32 DX = -2; DX <= 2; ++DX)
				{
					SetFunctionModule(CX + DX, CY + DY, FMath::Max(FMath::Abs(DX), FMath::Abs(DY)) != 1);
				}
			}
		}

		void DrawFormatBits(int32 EccLevel, int32 Mask)
		{
			const int32 Data = (ECC_FORMAT_BITS[EccLevel] << 3) | Mask;
			int32 Rem = Data;
			for (int32 I = 0; I < 10; ++I)
			{
				Rem = (Rem << 1) ^ ((Rem >> 9) * 0x537);
			}
			const int32 Bits = ((Data << 10) | Rem) ^ 0x5412;

			for (int32 I = 0; I <= 5; ++I) { SetFunctionModule(8, I, ((Bits >> I) & 1) != 0); }
			SetFunctionModule(8, 7, ((Bits >> 6) & 1) != 0);
			SetFunctionModule(8, 8, ((Bits >> 7) & 1) != 0);
			SetFunctionModule(7, 8, ((Bits >> 8) & 1) != 0);
			for (int32 I = 9; I < 15; ++I) { SetFunctionModule(14 - I, 8, ((Bits >> I) & 1) != 0); }

			for (int32 I = 0; I < 8; ++I) { SetFunctionModule(Size - 1 - I, 8, ((Bits >> I) & 1) != 0); }
			for (int32 I = 8; I < 15; ++I) { SetFunctionModule(8, Size - 15 + I, ((Bits >> I) & 1) != 0); }
			SetFunctionModule(8, Size - 8, true);
		}

		void DrawVersionBits()
		{
			if (Version < 7)
			{
				return;
			}
			int32 Rem = Version;
			for (int32 I = 0; I < 12; ++I)
			{
				Rem = (Rem << 1) ^ ((Rem >> 11) * 0x1F25);
			}
			const int32 Bits = (Version << 12) | Rem;
			for (int32 I = 0; I < 18; ++I)
			{
				const bool bBit = ((Bits >> I) & 1) != 0;
				const int32 A = Size - 11 + I % 3;
				const int32 B = I / 3;
				SetFunctionModule(A, B, bBit);
				SetFunctionModule(B, A, bBit);
			}
		}

		void DrawFunctionPatterns(int32 EccLevel)
		{
			// Timing patterns
			for (int32 I = 0; I < Size; ++I)
			{
				SetFunctionModule(6, I, (I % 2) == 0);
				SetFunctionModule(I, 6, (I % 2) == 0);
			}

			// Finder patterns
			DrawFinderPattern(3, 3);
			DrawFinderPattern(Size - 4, 3);
			DrawFinderPattern(3, Size - 4);

			// Alignment patterns
			const TArray<int32> AlignPos = GetAlignmentPatternPositions(Version);
			const int32 NumAlign = AlignPos.Num();
			for (int32 I = 0; I < NumAlign; ++I)
			{
				for (int32 J = 0; J < NumAlign; ++J)
				{
					if (!((I == 0 && J == 0) || (I == 0 && J == NumAlign - 1) || (I == NumAlign - 1 && J == 0)))
					{
						DrawAlignmentPattern(AlignPos[I], AlignPos[J]);
					}
				}
			}

			DrawFormatBits(EccLevel, 0);
			DrawVersionBits();
		}

		void DrawCodewords(const TArray<uint8>& AllCodewords)
		{
			int32 BitIndex = 0;
			const int32 TotalBits = AllCodewords.Num() * 8;

			for (int32 Right = Size - 1; Right >= 1; Right -= 2)
			{
				if (Right == 6)
				{
					Right = 5;
				}
				for (int32 Vert = 0; Vert < Size; ++Vert)
				{
					for (int32 J = 0; J < 2; ++J)
					{
						const int32 X = Right - J;
						const bool bUpward = (((Right + 1) & 2) == 0);
						const int32 Y = bUpward ? (Size - 1 - Vert) : Vert;
						if (IsFunction[Y * Size + X] == 0 && BitIndex < TotalBits)
						{
							const bool bDark = ((AllCodewords[BitIndex >> 3] >> (7 - (BitIndex & 7))) & 1) != 0;
							Modules[Y * Size + X] = bDark ? 1 : 0;
							++BitIndex;
						}
					}
				}
			}
		}

		void ApplyMask(int32 Mask)
		{
			for (int32 Y = 0; Y < Size; ++Y)
			{
				for (int32 X = 0; X < Size; ++X)
				{
					if (IsFunction[Y * Size + X] != 0)
					{
						continue;
					}
					bool bInvert = false;
					switch (Mask)
					{
					case 0: bInvert = ((X + Y) % 2) == 0; break;
					case 1: bInvert = (Y % 2) == 0; break;
					case 2: bInvert = (X % 3) == 0; break;
					case 3: bInvert = ((X + Y) % 3) == 0; break;
					case 4: bInvert = ((X / 3 + Y / 2) % 2) == 0; break;
					case 5: bInvert = ((X * Y) % 2 + (X * Y) % 3) == 0; break;
					case 6: bInvert = (((X * Y) % 2 + (X * Y) % 3) % 2) == 0; break;
					case 7: bInvert = (((X + Y) % 2 + (X * Y) % 3) % 2) == 0; break;
					default: break;
					}
					if (bInvert)
					{
						Modules[Y * Size + X] ^= 1;
					}
				}
			}
		}

		int32 GetPenaltyScore() const
		{
			int32 Result = 0;

			// Rule 1 & 3: Horizontal runs & finder-like patterns
			for (int32 Y = 0; Y < Size; ++Y)
			{
				int32 RunColor = -1;
				int32 RunLen = 0;
				int32 History[7] = { 0 };
				auto PushRun = [&](int32 Len)
				{
					FMemory::Memmove(&History[1], &History[0], 6 * sizeof(int32));
					History[0] = Len;
				};
				auto HasFinderLike = [&]() -> bool
				{
					const int32 N = History[1];
					if (N <= 0) { return false; }
					const bool bCore = (History[2] == N && History[3] == 3 * N && History[4] == N && History[5] == N);
					return bCore && (History[0] >= 4 * N || History[6] >= 4 * N);
				};

				for (int32 X = 0; X < Size; ++X)
				{
					const int32 Color = Modules[Y * Size + X];
					if (Color == RunColor)
					{
						++RunLen;
						if (RunLen == 5) { Result += 3; }
						else if (RunLen > 5) { Result += 1; }
					}
					else
					{
						if (RunLen > 0)
						{
							PushRun(RunLen);
							if (RunColor == 0 && HasFinderLike()) { Result += 40; }
						}
						RunColor = Color;
						RunLen = 1;
					}
				}
				PushRun(RunLen);
				if (RunColor == 0 && HasFinderLike()) { Result += 40; }
			}

			// Rule 1 & 3: Vertical runs
			for (int32 X = 0; X < Size; ++X)
			{
				int32 RunColor = -1;
				int32 RunLen = 0;
				int32 History[7] = { 0 };
				auto PushRun = [&](int32 Len)
				{
					FMemory::Memmove(&History[1], &History[0], 6 * sizeof(int32));
					History[0] = Len;
				};
				auto HasFinderLike = [&]() -> bool
				{
					const int32 N = History[1];
					if (N <= 0) { return false; }
					const bool bCore = (History[2] == N && History[3] == 3 * N && History[4] == N && History[5] == N);
					return bCore && (History[0] >= 4 * N || History[6] >= 4 * N);
				};

				for (int32 Y = 0; Y < Size; ++Y)
				{
					const int32 Color = Modules[Y * Size + X];
					if (Color == RunColor)
					{
						++RunLen;
						if (RunLen == 5) { Result += 3; }
						else if (RunLen > 5) { Result += 1; }
					}
					else
					{
						if (RunLen > 0)
						{
							PushRun(RunLen);
							if (RunColor == 0 && HasFinderLike()) { Result += 40; }
						}
						RunColor = Color;
						RunLen = 1;
					}
				}
				PushRun(RunLen);
				if (RunColor == 0 && HasFinderLike()) { Result += 40; }
			}

			// Rule 2: 2x2 blocks of same color
			for (int32 Y = 0; Y < Size - 1; ++Y)
			{
				for (int32 X = 0; X < Size - 1; ++X)
				{
					const uint8 C = Modules[Y * Size + X];
					if (C == Modules[Y * Size + (X + 1)] && C == Modules[(Y + 1) * Size + X] && C == Modules[(Y + 1) * Size + (X + 1)])
					{
						Result += 3;
					}
				}
			}

			// Rule 4: Balance of dark and light modules
			int32 DarkCount = 0;
			for (uint8 M : Modules)
			{
				DarkCount += M;
			}
			const int32 Total = Size * Size;
			const int32 K = FMath::Max(0, (FMath::Abs(DarkCount * 20 - Total * 10) + Total - 1) / Total - 1);
			Result += K * 10;

			return Result;
		}
	};

	static bool EncodeBytesToQR(const uint8* Payload, int32 PayloadLen, int32 EccLevel, FQRGrid& OutGrid)
	{
		// Find smallest version (1..40) that fits Byte mode payload
		int32 Version = 0;
		for (int32 V = 1; V <= 40; ++V)
		{
			const int32 CharCountBits = (V <= 9) ? 8 : 16;
			const int32 RequiredBits = 4 + CharCountBits + PayloadLen * 8;
			const int32 CapacityBits = GetNumDataCodewords(V, EccLevel) * 8;
			if (RequiredBits <= CapacityBits)
			{
				Version = V;
				break;
			}
		}

		if (Version == 0)
		{
			return false;
		}

		const int32 DataCodewordsCap = GetNumDataCodewords(Version, EccLevel);
		const int32 CapacityBits = DataCodewordsCap * 8;

		// Build bit stream
		TArray<uint8> Bits;
		Bits.Reserve(CapacityBits);
		auto AppendBits = [&Bits](uint32 Value, int32 NumBits)
		{
			for (int32 I = NumBits - 1; I >= 0; --I)
			{
				Bits.Add(static_cast<uint8>((Value >> I) & 1));
			}
		};

		// Byte mode indicator (0100) + character count + payload bytes
		AppendBits(0x4, 4);
		AppendBits(static_cast<uint32>(PayloadLen), (Version <= 9) ? 8 : 16);
		for (int32 I = 0; I < PayloadLen; ++I)
		{
			AppendBits(Payload[I], 8);
		}

		// Terminator (up to 4 zero bits)
		const int32 TerminatorLen = FMath::Min(4, CapacityBits - Bits.Num());
		AppendBits(0, TerminatorLen);

		// Pad to byte boundary
		while ((Bits.Num() % 8) != 0)
		{
			Bits.Add(0);
		}

		// Pack bits into data codewords
		TArray<uint8> DataCodewords;
		DataCodewords.Reserve(DataCodewordsCap);
		for (int32 I = 0; I < Bits.Num(); I += 8)
		{
			uint8 Byte = 0;
			for (int32 B = 0; B < 8; ++B)
			{
				Byte = static_cast<uint8>((Byte << 1) | Bits[I + B]);
			}
			DataCodewords.Add(Byte);
		}

		// Pad with alternating 0xEC / 0x11
		for (uint8 PadByte = 0xEC; DataCodewords.Num() < DataCodewordsCap; PadByte ^= (0xEC ^ 0x11))
		{
			DataCodewords.Add(PadByte);
		}

		// Split into RS blocks and interleave data + ECC codewords
		const int32 NumBlocks = NUM_ERROR_CORRECTION_BLOCKS[EccLevel][Version];
		const int32 BlockEccLen = ECC_CODEWORDS_PER_BLOCK[EccLevel][Version];
		const int32 RawCodewords = GetNumRawDataModules(Version) / 8;
		const int32 NumShortBlocks = NumBlocks - (RawCodewords % NumBlocks);
		const int32 ShortBlockLen = RawCodewords / NumBlocks;

		const TArray<uint8> Divisor = ReedSolomonComputeDivisor(BlockEccLen);
		TArray<TArray<uint8>> DataBlocks;
		TArray<TArray<uint8>> EccBlocks;
		DataBlocks.Reserve(NumBlocks);
		EccBlocks.Reserve(NumBlocks);

		int32 Offset = 0;
		for (int32 B = 0; B < NumBlocks; ++B)
		{
			const int32 DataLen = ShortBlockLen - BlockEccLen + ((B < NumShortBlocks) ? 0 : 1);
			TArray<uint8> Block;
			Block.Append(DataCodewords.GetData() + Offset, DataLen);
			Offset += DataLen;

			EccBlocks.Add(ReedSolomonComputeRemainder(Block.GetData(), Block.Num(), Divisor));
			DataBlocks.Add(MoveTemp(Block));
		}

		TArray<uint8> AllCodewords;
		AllCodewords.Reserve(RawCodewords);
		const int32 MaxDataLen = ShortBlockLen - BlockEccLen + 1;
		for (int32 I = 0; I < MaxDataLen; ++I)
		{
			for (int32 B = 0; B < NumBlocks; ++B)
			{
				if (I < DataBlocks[B].Num())
				{
					AllCodewords.Add(DataBlocks[B][I]);
				}
			}
		}
		for (int32 I = 0; I < BlockEccLen; ++I)
		{
			for (int32 B = 0; B < NumBlocks; ++B)
			{
				AllCodewords.Add(EccBlocks[B][I]);
			}
		}

		// Build grid and pick optimal mask (0..7)
		OutGrid = FQRGrid(Version);
		OutGrid.DrawFunctionPatterns(EccLevel);
		OutGrid.DrawCodewords(AllCodewords);

		int32 BestMask = 0;
		int32 BestPenalty = MAX_int32;
		for (int32 Mask = 0; Mask < 8; ++Mask)
		{
			OutGrid.ApplyMask(Mask);
			OutGrid.DrawFormatBits(EccLevel, Mask);
			const int32 Penalty = OutGrid.GetPenaltyScore();
			if (Penalty < BestPenalty)
			{
				BestPenalty = Penalty;
				BestMask = Mask;
			}
			OutGrid.ApplyMask(Mask); // Undo mask
		}

		OutGrid.ApplyMask(BestMask);
		OutGrid.DrawFormatBits(EccLevel, BestMask);
		return true;
	}
}

UTexture2D* UQRCodeTool::GenerateQRCodeTexture(
	const FString& Text,
	int32 PixelSize,
	EQRCodeErrorCorrection ErrorCorrection,
	int32 QuietZoneModules,
	FLinearColor ForegroundColor,
	FLinearColor BackgroundColor)
{
	if (Text.IsEmpty())
	{
		return nullptr;
	}

	const FTCHARToUTF8 Utf8(*Text);
	if (Utf8.Length() <= 0)
	{
		return nullptr;
	}

	int32 EccIndex = 1; // Medium
	switch (ErrorCorrection)
	{
	case EQRCodeErrorCorrection::Low:      EccIndex = 0; break;
	case EQRCodeErrorCorrection::Medium:   EccIndex = 1; break;
	case EQRCodeErrorCorrection::Quartile: EccIndex = 2; break;
	case EQRCodeErrorCorrection::High:     EccIndex = 3; break;
	default:                               EccIndex = 1; break;
	}

	SuperToolQRImpl::FQRGrid Grid(1);
	if (!SuperToolQRImpl::EncodeBytesToQR(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length(), EccIndex, Grid))
	{
		return nullptr;
	}

	const int32 Border = FMath::Clamp(QuietZoneModules, 0, 16);
	const int32 TotalModules = Grid.Size + Border * 2;
	const int32 TargetSize = FMath::Clamp(PixelSize, 64, 4096);

	// 尽量取整数倍缩放，保证每个模块像素绝对均匀、无锯齿变形
	const int32 Scale = FMath::Max(1, TargetSize / TotalModules);
	const int32 TexSize = TotalModules * Scale;

	UTexture2D* Texture = UTexture2D::CreateTransient(TexSize, TexSize, PF_B8G8R8A8);
	if (!Texture || !Texture->GetPlatformData() || Texture->GetPlatformData()->Mips.Num() == 0)
	{
		return nullptr;
	}

	Texture->SRGB = true;
	Texture->Filter = TF_Nearest;
	Texture->AddressX = TA_Clamp;
	Texture->AddressY = TA_Clamp;

	const FColor Fg = ForegroundColor.ToFColor(true);
	const FColor Bg = BackgroundColor.ToFColor(true);

	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	uint8* Dest = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	if (!Dest)
	{
		return nullptr;
	}

	for (int32 PY = 0; PY < TexSize; ++PY)
	{
		const int32 MY = (PY / Scale) - Border;
		uint8* Row = Dest + static_cast<int64>(PY) * TexSize * 4;
		for (int32 PX = 0; PX < TexSize; ++PX)
		{
			const int32 MX = (PX / Scale) - Border;
			const FColor& C = Grid.GetModule(MX, MY) ? Fg : Bg;
			const int32 Off = PX * 4;
			Row[Off + 0] = C.B;
			Row[Off + 1] = C.G;
			Row[Off + 2] = C.R;
			Row[Off + 3] = C.A;
		}
	}

	Mip.BulkData.Unlock();
	Texture->UpdateResource();
	return Texture;
}
