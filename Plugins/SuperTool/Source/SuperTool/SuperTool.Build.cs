using UnrealBuildTool;

public class SuperTool : ModuleRules
{
    public SuperTool(ReadOnlyTargetRules Target) : base(Target)
    {
        // PCH 使用模式
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // Internal shared implementation headers. Keeping these paths private
        // prevents Blueprint adapters from becoming the dependency direction
        // for future Verse/runtime adapters.
        PrivateIncludePaths.Add(ModuleDirectory + "/Private/Core");

        // 公共依赖模块（蓝图节点、运行时都可以使用）
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",         // UE核心
            "SuperToolCore",// SuperTool language-neutral runtime contract
            "CoreUObject",  // UObject系统
            "Engine",       // 引擎核心
            "Slate",        // UI框架
            "SlateCore",    // UI核心模块
            "RHI",          // 渲染硬件接口
            "RenderCore",   // 渲染核心模块
            "ImageWrapper", // 图片编码/解码（PNG JPG等）
            "Networking",   // 网络模块（注意大小写）
            "Sockets"       // Socket通信（UDP/TCP）
        });

        // 私有依赖模块（只在CPP内部使用）
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "ImageCore",       // 现代 FImage / FImageView 图像像素处理（UE 5.1+）
            "WebSockets",      // WebSocket客户端（IWebSocket / FWebSocketsModule）
            "HTTP",            // HTTP客户端（IHttpRequest / FHttpModule）
            "Json",            // JSON序列化与解析（FJsonObject / FJsonSerializer）
            "ApplicationCore"  // 剪贴板与系统应用工具（FPlatformApplicationMisc）
        });

        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            PublicSystemLibraries.Add("Setupapi.lib");
        }
    }
}
