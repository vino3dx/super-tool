#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Engine/Texture2D.h"
#include "SuperToolQR.generated.h"

/**
 * QR code error correction level (ISO/IEC 18004).
 * 二维码纠错等级（ISO/IEC 18004 标准）。
 */
UENUM(BlueprintType)
enum class EQRCodeErrorCorrection : uint8
{
	/** ~7% error recovery. / 约 7% 纠错能力（容量最大）。 */
	Low      UMETA(DisplayName = "Low (~7%)", ToolTip = "Recovers ~7% of codewords. / 约 7% 纠错能力。"),
	/** ~15% error recovery (recommended default). / 约 15% 纠错能力（推荐默认）。 */
	Medium   UMETA(DisplayName = "Medium (~15%)", ToolTip = "Recovers ~15% of codewords (default). / 约 15% 纠错能力（默认）。"),
	/** ~25% error recovery. / 约 25% 纠错能力。 */
	Quartile UMETA(DisplayName = "Quartile (~25%)", ToolTip = "Recovers ~25% of codewords. / 约 25% 纠错能力。"),
	/** ~30% error recovery (best for logos or harsh lighting). / 约 30% 纠错能力（适合大屏远距离扫码）。 */
	High     UMETA(DisplayName = "High (~30%)", ToolTip = "Recovers ~30% of codewords. / 约 30% 纠错能力。")
};

/**
 * Pure C++ runtime QR code generator producing crisp Texture2D assets for UMG, materials, and PNG export.
 * 纯 C++ 零依赖运行时二维码生成库，直接生成清晰锐利的 Texture2D，可用于 UMG、材质或导出 PNG。
 * 继承关系：UQRCodeTool -> UBlueprintFunctionLibrary。
 * Inheritance: UQRCodeTool -> UBlueprintFunctionLibrary.
 */
UCLASS(meta = (DisplayName = "SuperTool QR Code Tool"))
class SUPERTOOL_API UQRCodeTool : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Generate a QR code Texture2D from any UTF-8 text or URL (ISO/IEC 18004, Versions 1-40).
	 * 根据任意 UTF-8 文本或网址生成二维码 Texture2D（符合 ISO/IEC 18004，自动选择 1–40 版本）。
	 *
	 * @param Text UTF-8 text or URL to encode. 要编码的文本或网址（支持中文）。
	 * @param PixelSize Target output texture width/height in pixels (minimum 64, default 512). 目标纹理宽高（像素，最小 64，默认 512）。
	 * @param ErrorCorrection Error correction level (L/M/Q/H). 纠错等级。
	 * @param QuietZoneModules Quiet zone border thickness in QR modules (standard is 4). 静区白边宽度（模块数，标准为 4）。
	 * @param ForegroundColor Dark module color (default black). 前景色（默认黑色）。
	 * @param BackgroundColor Background color (default white). 背景色（默认白色）。
	 * @return Generated Texture2D (TF_Nearest, PF_B8G8R8A8), or nullptr if Text is empty or exceeds max QR capacity. 成功返回 Texture2D，失败返回 nullptr。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|QRCode", meta = (DisplayName = "Generate QR Code Texture"))
	static UTexture2D* GenerateQRCodeTexture(
		const FString& Text,
		int32 PixelSize = 512,
		EQRCodeErrorCorrection ErrorCorrection = EQRCodeErrorCorrection::Medium,
		int32 QuietZoneModules = 4,
		FLinearColor ForegroundColor = FLinearColor::Black,
		FLinearColor BackgroundColor = FLinearColor::White
	);
};
