#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SuperToolSystem.generated.h"

/**
 * Runtime desktop and system utility library for Blueprints.
 * Covers clipboard, external processes, URL/folder opening, command-line arguments, timestamps, and Base64.
 * 运行时桌面与系统工具蓝图函数库：剪贴板、外部进程启动、打开网页/文件夹、命令行参数、时间戳与 Base64 编解码。
 */
UCLASS()
class SUPERTOOL_API USystemTool : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Copy UTF-8 text to the system clipboard.
	 * 复制文本到系统剪贴板。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|System", meta = (DisplayName = "Copy Text To Clipboard"))
	static void CopyTextToClipboard(const FString& Text);

	/**
	 * Read text from the system clipboard.
	 * 从系统剪贴板读取文本。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|System", meta = (DisplayName = "Paste Text From Clipboard"))
	static FString PasteTextFromClipboard();

	/**
	 * Launch an external executable without blocking the game thread.
	 * 启动外部可执行程序（不阻塞游戏线程）。
	 *
	 * @param ExecutablePath Full path or executable name in PATH. 可执行文件路径或系统 PATH 中的程序名。
	 * @param Arguments Optional command-line arguments. 可选命令行参数。
	 * @param bHidden Launch the process hidden if supported by OS. 是否隐藏窗口启动。
	 * @param OutProcessId OS process ID when launched successfully. 启动成功时返回系统进程 ID。
	 * @return True if the process was started. 启动成功返回 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|System", meta = (DisplayName = "Launch External Process"))
	static bool LaunchExternalProcess(const FString& ExecutablePath, const FString& Arguments, bool bHidden, int32& OutProcessId);

	/**
	 * Open an http:// or https:// URL in the default system browser.
	 * 使用系统默认浏览器打开 http:// 或 https:// 网页链接。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|System", meta = (DisplayName = "Open URL In Browser"))
	static bool OpenURLInBrowser(const FString& URL);

	/**
	 * Open a folder in the OS file explorer (supports relative or absolute paths).
	 * 在系统资源管理器中打开指定文件夹（支持相对路径或绝对路径）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|System", meta = (DisplayName = "Open Folder In Explorer"))
	static bool OpenFolderInExplorer(const FString& FolderPath);

	/**
	 * Read a command-line argument in "-Key=Value" format (pass Key without leading "-" or "=").
	 * 读取 "-Key=Value" 格式的启动命令行参数（Key 无需包含前导 "-" 或 "="）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Get Command Line Argument"))
	static FString GetCommandLineArgumentValue(const FString& Key, const FString& DefaultValue, bool& bFound);

	/**
	 * Check whether a command-line flag such as "-MyFlag" is present (pass Flag without leading "-").
	 * 检查启动命令行中是否包含指定开关标志（如 "-MyFlag"，传入时无需带 "-"）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Has Command Line Flag"))
	static bool HasCommandLineFlag(const FString& Flag);

	/**
	 * Read a system environment variable by name.
	 * 按名称读取系统环境变量。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Get Environment Variable"))
	static FString GetSystemEnvironmentVariable(const FString& VariableName);

	/**
	 * Get the current UTC Unix timestamp in seconds.
	 * 获取当前 UTC Unix 时间戳（秒）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Get Unix Timestamp (Seconds)"))
	static int64 GetUnixTimestampSeconds();

	/**
	 * Get the current UTC Unix timestamp in milliseconds.
	 * 获取当前 UTC Unix 时间戳（毫秒）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Get Unix Timestamp (Milliseconds)"))
	static int64 GetUnixTimestampMilliseconds();

	/**
	 * Format the current local date and time (e.g. "%Y-%m-%d %H:%M:%S").
	 * 格式化当前本地日期时间（如 "%Y-%m-%d %H:%M:%S"）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Get Formatted Local Time"))
	static FString GetFormattedLocalTime(const FString& Format = TEXT("%Y-%m-%d %H:%M:%S"));

	/**
	 * Get the local computer / machine host name.
	 * 获取本机计算机名称（主机名）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Get Machine Name"))
	static FString GetMachineName();

	/**
	 * Get the runtime base directory: ProjectDir in Editor, LaunchDir in packaged builds.
	 * 获取运行时基准目录：编辑器下返回项目目录，打包后返回可执行文件所在目录。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Get Project Or Launch Directory"))
	static FString GetProjectOrLaunchDirectory();

	/**
	 * Encode a UTF-8 string into Base64.
	 * 将 UTF-8 字符串编码为 Base64 字符串。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Base64 Encode"))
	static FString Base64Encode(const FString& PlainText);

	/**
	 * Decode a Base64 string back into UTF-8 text.
	 * 将 Base64 字符串解码回 UTF-8 文本。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Base64 Decode"))
	static FString Base64Decode(const FString& Base64Text, bool& bSuccess);

	/**
	 * Compute lowercase hexadecimal MD5 hash of a UTF-8 string.
	 * 计算 UTF-8 字符串的小写十六进制 MD5 哈希值（32 位）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Compute MD5"))
	static FString ComputeMD5(const FString& Input);

	/**
	 * Compute lowercase hexadecimal MD5 hash of a file on disk (streamed in chunks for large files).
	 * 计算本地文件的 MD5 哈希值（分块流式读取，支持大文件，支持相对与绝对路径）。
	 */
	UFUNCTION(BlueprintCallable, Category = "SuperTool|System", meta = (DisplayName = "Compute File MD5"))
	static FString ComputeFileMD5(const FString& FilePath, bool& bSuccess);

	/**
	 * Compute lowercase hexadecimal SHA-256 hash of a UTF-8 string.
	 * 计算 UTF-8 字符串的小写十六进制 SHA-256 哈希值（64 位）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Compute SHA256"))
	static FString ComputeSHA256(const FString& Input);

	/**
	 * Compute lowercase hexadecimal HMAC-SHA256 signature for API authentication.
	 * 计算 UTF-8 文本的 HMAC-SHA256 签名（常用于第三方 HTTP API 鉴权签名）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Compute HMAC-SHA256"))
	static FString ComputeHMACSHA256(const FString& Key, const FString& Message);

	/**
	 * Percent-encode a string for safe use in URL query parameters.
	 * 对字符串进行 URL 百分号编码（用于拼接 HTTP 查询参数）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "URL Encode"))
	static FString URLEncode(const FString& Input);

	/**
	 * Decode a percent-encoded URL string.
	 * 对 URL 编码的字符串进行解码。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "URL Decode"))
	static FString URLDecode(const FString& Input);

	/**
	 * Get local IPv4 addresses of active network adapters on this machine.
	 * 获取本机活动网卡的 IPv4 地址列表（可选是否包含回环地址 127.0.0.1）。
	 */
	UFUNCTION(BlueprintPure, Category = "SuperTool|System", meta = (DisplayName = "Get Local IP Addresses"))
	static TArray<FString> GetLocalIPAddresses(bool bIncludeLoopback = false);
};
