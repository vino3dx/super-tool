#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SuperToolCSV.generated.h"

/**
 * A single row of cells in a CSV table.
 * CSV 表格中的单行单元格数据。
 */
USTRUCT(BlueprintType)
struct SUPERTOOL_API FSuperToolCSVRow
{
	GENERATED_BODY()

	/** Ordered cell values in this row. / 当前行按列顺序排列的单元格文本。 */
	UPROPERTY(BlueprintReadWrite, Category = "SuperTool|CSV")
	TArray<FString> Columns;
};

/**
 * RFC 4180 compliant external CSV reading, writing, and appending library for Blueprints.
 * 符合 RFC 4180 标准的外部 CSV 表格读写蓝图函数库（支持引号包裹、单元格内逗号与换行转义，打包后可用）。
 * 继承关系：UCSVTool -> UBlueprintFunctionLibrary。
 * Inheritance: UCSVTool -> UBlueprintFunctionLibrary.
 */
UCLASS(meta = (DisplayName = "SuperTool CSV Tool"))
class SUPERTOOL_API UCSVTool : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Parse a CSV text string into rows and columns (supports quoted fields, escaped quotes, and multiline cells).
	 * 将 CSV 文本字符串解析为行列结构（支持双引号字段、"" 转义及单元格内换行）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|CSV", meta = (DisplayName = "Parse CSV String"))
	static TArray<FSuperToolCSVRow> ParseCSVString(const FString& CSVContent);

	/**
	 * Serialize rows and columns into a standard RFC 4180 CSV string.
	 * 将行列数据序列化为标准 RFC 4180 CSV 文本字符串。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|CSV", meta = (DisplayName = "Build CSV String"))
	static FString BuildCSVString(const TArray<FSuperToolCSVRow>& Rows);

	/**
	 * Read and parse an external CSV file from disk (supports relative or absolute paths).
	 * 从磁盘读取并解析外部 CSV 文件（支持相对路径与绝对路径）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|CSV", meta = (DisplayName = "Read CSV File"))
	static TArray<FSuperToolCSVRow> ReadCSVFile(const FString& FilePath, bool& bSuccess);

	/**
	 * Write rows to a UTF-8 CSV file on disk (auto-creates parent directories, overwrites existing file).
	 * 将行列数据写入 UTF-8 CSV 文件（自动创建父目录，覆盖已有文件）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|CSV", meta = (DisplayName = "Write CSV File"))
	static bool WriteCSVFile(const FString& FilePath, const TArray<FSuperToolCSVRow>& Rows);

	/**
	 * Append a single row to a CSV file (creates the file and parent directories if missing).
	 * 向 CSV 文件末尾追加一行数据（文件或父目录不存在时自动创建，常用于日志与数据采集）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|CSV", meta = (DisplayName = "Append CSV Row"))
	static bool AppendCSVRow(const FString& FilePath, const TArray<FString>& Columns);
};
