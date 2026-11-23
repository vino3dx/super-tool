#include "WindowTool.h"
#include "SuperToolCompat.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Slate/SceneViewport.h"
#include "Widgets/SWindow.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogSuperToolWindow, Log, All);

namespace SuperToolWindowInternal
{
    static TSharedPtr<SWindow> GetActiveGameWindow()
    {
        if (GEngine && GEngine->GameViewport)
        {
            return GEngine->GameViewport->GetWindow();
        }
        return nullptr;
    }

    static void MoveSlateWindow(const TSharedRef<SWindow>& Window, const FVector2D& Position)
    {
#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 2, 0)
        Window->MoveWindowTo(FVector2f(static_cast<float>(Position.X), static_cast<float>(Position.Y)));
#else
        Window->MoveWindowTo(Position);
#endif
    }

    static void ResizeSlateWindow(const TSharedRef<SWindow>& Window, const FVector2D& Size)
    {
#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 2, 0)
        Window->Resize(FVector2f(static_cast<float>(Size.X), static_cast<float>(Size.Y)));
#else
        Window->Resize(Size);
#endif
    }

    static FVector2D GetSlateWindowPosition(const TSharedRef<SWindow>& Window)
    {
#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 2, 0)
        const FVector2f Pos = Window->GetPositionInScreen();
        return FVector2D(static_cast<double>(Pos.X), static_cast<double>(Pos.Y));
#else
        return Window->GetPositionInScreen();
#endif
    }

    static FVector2D GetSlateWindowSize(const TSharedRef<SWindow>& Window)
    {
#if SUPERTOOL_UE_VERSION_AT_LEAST(5, 2, 0)
        const FVector2f Size = Window->GetSizeInScreen();
        return FVector2D(static_cast<double>(Size.X), static_cast<double>(Size.Y));
#else
        return Window->GetSizeInScreen();
#endif
    }
}

//================================================================================
// 设置窗口位置和尺寸大小
//================================================================================
// 设置窗口位置
void UWindowTool::SetGameWindowPosition(int32 PosX, int32 PosY)
{
    if (GEngine && GEngine->GameViewport)
    {
        TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
        if (Window.IsValid())
        {
            // 移动窗口到指定位置
            SuperToolWindowInternal::MoveSlateWindow(Window.ToSharedRef(), FVector2D(PosX, PosY));
            UE_LOG(LogSuperToolWindow, Log, TEXT("窗口已移动到位置 (%d, %d)"), PosX, PosY);
        }
        else
        {
            UE_LOG(LogSuperToolWindow, Warning, TEXT("无效的游戏窗口。"));
        }
    }
    else
    {
        UE_LOG(LogSuperToolWindow, Warning, TEXT("引擎或 GameViewport 不可用。"));
    }
}

// 设置窗口大小
void UWindowTool::SetGameWindowSize(int32 Width, int32 Height)
{
    if (GEngine && GEngine->GameViewport)
    {
        TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
        if (Window.IsValid())
        {
            // 调整窗口大小
            SuperToolWindowInternal::ResizeSlateWindow(Window.ToSharedRef(), FVector2D(Width, Height));
            UE_LOG(LogSuperToolWindow, Log, TEXT("窗口大小已调整为宽: %d, 高: %d"), Width, Height);
        }
        else
        {
            UE_LOG(LogSuperToolWindow, Warning, TEXT("无效的游戏窗口。"));
        }
    }
    else
    {
        UE_LOG(LogSuperToolWindow, Warning, TEXT("引擎或 GameViewport 不可用。"));
    }
}

// 获取窗口位置
FVector2D UWindowTool::GetGameWindowPosition()
{
    if (GEngine && GEngine->GameViewport)
    {
        TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
        if (Window.IsValid())
        {
            return SuperToolWindowInternal::GetSlateWindowPosition(Window.ToSharedRef());
        }
    }

    UE_LOG(LogSuperToolWindow, Warning, TEXT("无法获取窗口位置"));
    return FVector2D::ZeroVector;
}

// 获取窗口大小
FVector2D UWindowTool::GetGameWindowSize()
{
    if (GEngine && GEngine->GameViewport)
    {
        TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
        if (Window.IsValid())
        {
            return SuperToolWindowInternal::GetSlateWindowSize(Window.ToSharedRef());
        }
    }
    UE_LOG(LogSuperToolWindow, Warning, TEXT("无法获取窗口大小"));
    return FVector2D::ZeroVector;
}

void UWindowTool::SetWindowTitle(const FString& Title)
{
    if (const TSharedPtr<SWindow> Window = SuperToolWindowInternal::GetActiveGameWindow())
    {
        Window->SetTitle(FText::FromString(Title));
    }
}

bool UWindowTool::SetWindowAlwaysOnTop(bool bAlwaysOnTop)
{
#if PLATFORM_WINDOWS
    const TSharedPtr<SWindow> Window = SuperToolWindowInternal::GetActiveGameWindow();
    if (!Window.IsValid())
    {
        return false;
    }

    const TSharedPtr<FGenericWindow> NativeWindow = Window->GetNativeWindow();
    if (!NativeWindow.IsValid())
    {
        return false;
    }

    HWND Hwnd = static_cast<HWND>(NativeWindow->GetOSWindowHandle());
    if (!Hwnd)
    {
        return false;
    }

    return ::SetWindowPos(
        Hwnd,
        bAlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
        0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE
    ) != 0;
#else
    return false;
#endif
}

void UWindowTool::MinimizeWindow()
{
    if (const TSharedPtr<SWindow> Window = SuperToolWindowInternal::GetActiveGameWindow())
    {
        Window->Minimize();
    }
}

void UWindowTool::MaximizeWindow()
{
    if (const TSharedPtr<SWindow> Window = SuperToolWindowInternal::GetActiveGameWindow())
    {
        Window->Maximize();
    }
}

void UWindowTool::RestoreWindow()
{
    if (const TSharedPtr<SWindow> Window = SuperToolWindowInternal::GetActiveGameWindow())
    {
        Window->Restore();
    }
}

int32 UWindowTool::GetDisplayMonitorCount()
{
    if (FSlateApplication::IsInitialized())
    {
        FDisplayMetrics DisplayMetrics;
        FSlateApplication::Get().GetDisplayMetrics(DisplayMetrics);
        return DisplayMetrics.MonitorInfo.Num();
    }
    return 0;
}

TArray<FSuperToolMonitorInfo> UWindowTool::GetDisplayMonitors()
{
    TArray<FSuperToolMonitorInfo> Result;
    if (!FSlateApplication::IsInitialized())
    {
        return Result;
    }

    FDisplayMetrics DisplayMetrics;
    FSlateApplication::Get().GetDisplayMetrics(DisplayMetrics);
    Result.Reserve(DisplayMetrics.MonitorInfo.Num());

    for (const FMonitorInfo& Info : DisplayMetrics.MonitorInfo)
    {
        FSuperToolMonitorInfo Entry;
        Entry.Name = Info.Name;
        Entry.NativeWidth = Info.NativeWidth;
        Entry.NativeHeight = Info.NativeHeight;
        Entry.WorkAreaPosition = FVector2D(
            static_cast<double>(Info.WorkArea.Left),
            static_cast<double>(Info.WorkArea.Top)
        );
        Entry.WorkAreaSize = FVector2D(
            static_cast<double>(Info.WorkArea.Right - Info.WorkArea.Left),
            static_cast<double>(Info.WorkArea.Bottom - Info.WorkArea.Top)
        );
        Entry.bIsPrimary = Info.bIsPrimary;
        Result.Add(MoveTemp(Entry));
    }

    return Result;
}

bool UWindowTool::MoveWindowToMonitor(int32 MonitorIndex, bool bMatchWorkAreaSize)
{
    const TSharedPtr<SWindow> Window = SuperToolWindowInternal::GetActiveGameWindow();
    if (!Window.IsValid())
    {
        return false;
    }

    const TArray<FSuperToolMonitorInfo> Monitors = GetDisplayMonitors();
    if (!Monitors.IsValidIndex(MonitorIndex))
    {
        UE_LOG(LogSuperToolWindow, Warning, TEXT("显示器索引越界: %d (总数 %d)"), MonitorIndex, Monitors.Num());
        return false;
    }

    const FSuperToolMonitorInfo& Target = Monitors[MonitorIndex];
    SuperToolWindowInternal::MoveSlateWindow(Window.ToSharedRef(), Target.WorkAreaPosition);
    if (bMatchWorkAreaSize && Target.WorkAreaSize.X > 0.0 && Target.WorkAreaSize.Y > 0.0)
    {
        SuperToolWindowInternal::ResizeSlateWindow(Window.ToSharedRef(), Target.WorkAreaSize);
    }

    return true;
}
