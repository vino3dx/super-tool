#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SuperToolJson.generated.h"

/**
 * Lightweight JSON parsing, querying, and building library for Blueprints.
 * Supports dot paths and array indices such as "user.name" or "items[0].title".
 * 轻量级蓝图 JSON 解析、查询与构建工具库，支持点号路径与数组下标（如 "user.name"、"items[0].title"）。
 * 继承关系：UJsonTool -> UBlueprintFunctionLibrary。
 * Inheritance: UJsonTool -> UBlueprintFunctionLibrary.
 */
UCLASS(meta = (DisplayName = "SuperTool JSON Tool"))
class SUPERTOOL_API UJsonTool : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Check whether the string is valid JSON (object or array).
	 * 检查字符串是否为合法的 JSON（对象或数组）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Is Valid JSON"))
	static bool IsValidJson(const FString& JsonString);

	/**
	 * Format a JSON string as indented pretty text or compact single-line text.
	 * 格式化 JSON 字符串为带缩进的可读格式或单行紧凑格式。
	 *
	 * @param JsonString Input JSON text. 输入 JSON 文本。
	 * @param bPrettyPrint True for indented multi-line output; false for compact output. 为 true 输出带缩进格式，false 输出紧凑单行。
	 * @param bSuccess True if parsing and formatting succeeded. 解析与格式化成功时返回 true。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Format JSON"))
	static FString FormatJson(const FString& JsonString, bool bPrettyPrint, bool& bSuccess);

	/**
	 * Check whether a field exists at the given path (e.g. "data.user.id" or "items[0].name").
	 * 检查指定路径的字段是否存在（支持 "data.user.id" 或 "items[0].name"）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Has JSON Field"))
	static bool HasJsonField(const FString& JsonString, const FString& FieldPath);

	/**
	 * Read a string value at FieldPath. Objects/arrays are serialized back to compact JSON strings.
	 * 按路径读取字符串值；若目标为对象或数组，会自动序列化为紧凑 JSON 字符串。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Get JSON String"))
	static FString GetJsonString(const FString& JsonString, const FString& FieldPath, const FString& DefaultValue, bool& bFound);

	/**
	 * Read an integer value at FieldPath.
	 * 按路径读取整数值。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Get JSON Int"))
	static int32 GetJsonInt(const FString& JsonString, const FString& FieldPath, int32 DefaultValue, bool& bFound);

	/**
	 * Read a floating-point value at FieldPath.
	 * 按路径读取浮点数值。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Get JSON Float"))
	static float GetJsonFloat(const FString& JsonString, const FString& FieldPath, float DefaultValue, bool& bFound);

	/**
	 * Read a boolean value at FieldPath.
	 * 按路径读取布尔值。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Get JSON Bool"))
	static bool GetJsonBool(const FString& JsonString, const FString& FieldPath, bool DefaultValue, bool& bFound);

	/**
	 * Read a JSON array at FieldPath as an array of strings (nested objects/arrays become JSON strings).
	 * Leave FieldPath empty to read a root-level JSON array.
	 * 按路径读取 JSON 数组并返回字符串数组（嵌套对象/数组会转为 JSON 字符串）；FieldPath 留空可读取根级数组。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Get JSON Array"))
	static TArray<FString> GetJsonArray(const FString& JsonString, const FString& FieldPath, bool& bFound);

	/**
	 * Set or insert a string field at FieldPath (creates intermediate objects if missing; empty JsonString starts from "{}").
	 * 设置或新增字符串字段（中间对象不存在会自动创建；JsonString 为空时默认从 "{}" 开始构建）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Set JSON String"))
	static FString SetJsonString(const FString& JsonString, const FString& FieldPath, const FString& Value, bool& bSuccess);

	/**
	 * Set or insert an integer field at FieldPath.
	 * 设置或新增整数字段。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Set JSON Int"))
	static FString SetJsonInt(const FString& JsonString, const FString& FieldPath, int32 Value, bool& bSuccess);

	/**
	 * Set or insert a float field at FieldPath.
	 * 设置或新增浮点数字段。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Set JSON Float"))
	static FString SetJsonFloat(const FString& JsonString, const FString& FieldPath, float Value, bool& bSuccess);

	/**
	 * Set or insert a boolean field at FieldPath.
	 * 设置或新增布尔字段。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Set JSON Bool"))
	static FString SetJsonBool(const FString& JsonString, const FString& FieldPath, bool Value, bool& bSuccess);

	/**
	 * Remove a field at FieldPath from a JSON object.
	 * 从 JSON 对象中移除指定路径的字段。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Remove JSON Field"))
	static FString RemoveJsonField(const FString& JsonString, const FString& FieldPath, bool& bSuccess);

	/**
	 * Build a JSON object string from a string-to-string map.
	 * 将字符串键值对 Map 构建为 JSON 对象字符串。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Make JSON From Map"))
	static FString MakeJsonFromMap(const TMap<FString, FString>& KeyValues, bool bPrettyPrint = false);

	/**
	 * Get all key names of a JSON object at FieldPath (leave FieldPath empty for the root object).
	 * 获取指定路径 JSON 对象的所有键名（FieldPath 留空可获取根对象的键名）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Get JSON Object Keys"))
	static TArray<FString> GetJsonObjectKeys(const FString& JsonString, const FString& FieldPath, bool& bFound);

	/**
	 * Get the number of elements in a JSON array at FieldPath (leave FieldPath empty for a root array).
	 * 获取指定路径 JSON 数组的元素个数（FieldPath 留空可获取根数组长度）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Get JSON Array Length"))
	static int32 GetJsonArrayLength(const FString& JsonString, const FString& FieldPath, bool& bFound);

	/**
	 * Append a string value to a JSON array at FieldPath (creates intermediate objects and the array if missing).
	 * 向指定路径的 JSON 数组追加字符串元素（中间对象或目标数组不存在时自动创建）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|JSON", meta = (DisplayName = "Append JSON Array String"))
	static FString AppendJsonArrayString(const FString& JsonString, const FString& FieldPath, const FString& Value, bool& bSuccess);
};
