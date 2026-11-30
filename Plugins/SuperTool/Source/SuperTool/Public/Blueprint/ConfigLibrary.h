#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ConfigLibrary.generated.h"

/**
 * INI configuration read/write library.
 * Uses ProjectDir in Editor and LaunchDir in packaged builds for relative paths; absolute paths are also supported.
 * INI 配置文件读写工具库：相对路径在编辑器下基于项目目录、打包后基于可执行文件目录，同时支持绝对路径。
 * 继承关系：UConfigLibrary -> UBlueprintFunctionLibrary。
 * Inheritance: UConfigLibrary -> UBlueprintFunctionLibrary.
 */
UCLASS(meta = (DisplayName = "SuperTool Config Library"))
class SUPERTOOL_API UConfigLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	// 读取INI配置到字符串
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config",
		meta = (ToolTip = "从可执行目录读取INI配置文件", CPP_Default_FileName = "Config.ini"))
	static FString ReadConfig
	(
		UPARAM(DisplayName = "FileName") const FString& FileName,
		UPARAM(DisplayName = "Section") const FString& Section,
		UPARAM(DisplayName = "Key") const FString& Key,
		UPARAM(DisplayName = "DefaultValue") const FString& DefaultValue
	);

	// 写入INI配置到字符串
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config",
		meta = (ToolTip = "将配置写入可执行目录的INI文件", CPP_Default_FileName = "Config.ini"))
	static void WriteConfig
	(
		UPARAM(DisplayName = "FileName") const FString& FileName,
		UPARAM(DisplayName = "Section") const FString& Section,
		UPARAM(DisplayName = "Key") const FString& Key,
		UPARAM(DisplayName = "Value") const FString& Value
	);

	/**
	 * Write a string value to an INI file and return whether the disk write succeeded.
	 * 写入字符串配置到 INI 文件，并返回是否成功写入磁盘。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config", meta = (DisplayName = "Write Config (Checked)"))
	static bool WriteConfigEx(const FString& FileName, const FString& Section, const FString& Key, const FString& Value);

	/**
	 * Read an integer value from an INI file; returns DefaultValue if missing or invalid.
	 * 从 INI 文件读取整数值，不存在或格式无效时返回 DefaultValue。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config", meta = (DisplayName = "Read Config Int"))
	static int32 ReadConfigInt(const FString& FileName, const FString& Section, const FString& Key, int32 DefaultValue = 0);

	/**
	 * Read a float value from an INI file; returns DefaultValue if missing or invalid.
	 * 从 INI 文件读取浮点数值，不存在或格式无效时返回 DefaultValue。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config", meta = (DisplayName = "Read Config Float"))
	static float ReadConfigFloat(const FString& FileName, const FString& Section, const FString& Key, float DefaultValue = 0.0f);

	/**
	 * Read a boolean value from an INI file (supports true/false, 1/0, yes/no).
	 * 从 INI 文件读取布尔值（支持 true/false、1/0、yes/no）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config", meta = (DisplayName = "Read Config Bool"))
	static bool ReadConfigBool(const FString& FileName, const FString& Section, const FString& Key, bool DefaultValue = false);

	/**
	 * Write an integer value to an INI file.
	 * 向 INI 文件写入整数值。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config", meta = (DisplayName = "Write Config Int"))
	static bool WriteConfigInt(const FString& FileName, const FString& Section, const FString& Key, int32 Value);

	/**
	 * Write a float value to an INI file.
	 * 向 INI 文件写入浮点数值。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config", meta = (DisplayName = "Write Config Float"))
	static bool WriteConfigFloat(const FString& FileName, const FString& Section, const FString& Key, float Value);

	/**
	 * Write a boolean value to an INI file.
	 * 向 INI 文件写入布尔值。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config", meta = (DisplayName = "Write Config Bool"))
	static bool WriteConfigBool(const FString& FileName, const FString& Section, const FString& Key, bool Value);

	/**
	 * Check whether a key exists in the specified INI file and section.
	 * 检查指定 INI 文件与节中是否存在该键。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|Config", meta = (DisplayName = "Has Config Key"))
	static bool HasConfigKey(const FString& FileName, const FString& Section, const FString& Key);

	/**
	 * Remove a key from the specified INI file and section.
	 * 从指定 INI 文件与节中移除该键。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|Config", meta = (DisplayName = "Remove Config Key"))
	static bool RemoveConfigKey(const FString& FileName, const FString& Section, const FString& Key);

private:

	// 获取配置文件完整路径（自动适配Editor/Shipping，并兼容绝对路径）
	static FString GetConfigPath(const FString& FileName);
};
