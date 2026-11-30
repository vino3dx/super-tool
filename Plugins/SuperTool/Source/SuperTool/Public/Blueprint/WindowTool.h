#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WindowTool.generated.h"

//************************************************************
// 设置窗口或屏幕功能模块
//************************************************************

/**
 * Connected display monitor information.
 * 已连接显示器的分辨率与工作区信息。
 */
USTRUCT(BlueprintType)
struct SUPERTOOL_API FSuperToolMonitorInfo
{
    GENERATED_BODY()

    /** Monitor display name. / 显示器名称。 */
    UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Window")
    FString Name;

    /** Native width in pixels. / 原生宽度（像素）。 */
    UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Window")
    int32 NativeWidth = 0;

    /** Native height in pixels. / 原生高度（像素）。 */
    UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Window")
    int32 NativeHeight = 0;

    /** Top-left coordinate of the monitor work area. / 工作区左上角坐标。 */
    UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Window")
    FVector2D WorkAreaPosition = FVector2D::ZeroVector;

    /** Width and height of the monitor work area. / 工作区宽高。 */
    UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Window")
    FVector2D WorkAreaSize = FVector2D::ZeroVector;

    /** Whether this monitor is the primary display. / 是否为主显示器。 */
    UPROPERTY(BlueprintReadOnly, Category = "SuperTool|Window")
    bool bIsPrimary = false;
};

/**
 * Runtime game-window and multi-monitor utility library.
 * 运行时游戏窗口与多显示器控制工具库。
 * 继承关系：UWindowTool -> UBlueprintFunctionLibrary。
 * Inheritance: UWindowTool -> UBlueprintFunctionLibrary.
 */
UCLASS(meta = (DisplayName = "SuperTool Window Tool"))
class SUPERTOOL_API UWindowTool : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // 设置游戏窗口的位置，PosX 窗口左上角的X坐标，PosY 窗口左上角的Y坐标
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Set Window Position"))
    static void SetGameWindowPosition(int32 PosX, int32 PosY);

    // 设置游戏窗口的大小,Width 窗口宽度,Height 窗口高度
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Set Window Size"))
    static void SetGameWindowSize(int32 Width, int32 Height);

    // 获取窗口位置
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Get Window Position"))
    static FVector2D GetGameWindowPosition();

    // 获取窗口大小
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Get Window Size"))
    static FVector2D GetGameWindowSize();

    /**
     * Set the game window title text.
     * 设置游戏窗口标题文本。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Set Window Title"))
    static void SetWindowTitle(const FString& Title);

    /**
     * Toggle whether the game window stays on top of other windows (Win64).
     * 设置游戏窗口是否始终置顶（Win64）。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Set Window Always On Top"))
    static bool SetWindowAlwaysOnTop(bool bAlwaysOnTop);

    /**
     * Minimize the game window.
     * 最小化游戏窗口。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Minimize Window"))
    static void MinimizeWindow();

    /**
     * Maximize the game window.
     * 最大化游戏窗口。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Maximize Window"))
    static void MaximizeWindow();

    /**
     * Restore the game window from minimized or maximized state.
     * 从最小化或最大化状态还原游戏窗口。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Restore Window"))
    static void RestoreWindow();

    /**
     * Get the number of connected display monitors.
     * 获取当前已连接的显示器数量。
     */
    UFUNCTION(BlueprintPure, Category = "SuperTool|Window", meta = (DisplayName = "Get Display Monitor Count"))
    static int32 GetDisplayMonitorCount();

    /**
     * Get detailed resolution and work-area information for all connected monitors.
     * 获取所有已连接显示器的分辨率与工作区信息。
     */
    UFUNCTION(BlueprintPure, Category = "SuperTool|Window", meta = (DisplayName = "Get Display Monitors"))
    static TArray<FSuperToolMonitorInfo> GetDisplayMonitors();

    /**
     * Move the game window to the specified monitor (0-based index), optionally resizing it to fill the monitor work area.
     * 将游戏窗口移动到指定索引的显示器（从 0 开始），可选同时将窗口调整为该显示器工作区大小。
     */
    UFUNCTION(BlueprintCallable, Category = "SuperTool|Window", meta = (DisplayName = "Move Window To Monitor"))
    static bool MoveWindowToMonitor(int32 MonitorIndex, bool bMatchWorkAreaSize = false);
};
