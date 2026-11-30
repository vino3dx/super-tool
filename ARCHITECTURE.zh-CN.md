# SuperTool 架构说明

SuperTool 采用“核心契约 + 适配层”的结构。当前蓝图功能保持完整，未来 Verse 只需要新增适配器，不需要重写网络、文件或数据处理逻辑。

## 目录结构

```text
Plugins/SuperTool/Source/SuperTool/
├── Public/
│   ├── Shared/                  # 蓝图与未来脚本都可能使用的 UE 数据契约
│   │   └── SuperToolResult.h
│   ├── Blueprint/               # 当前蓝图适配层（UCLASS/USTRUCT/UFUNCTION）
│   └── *.h                      # 旧 include 路径兼容转发头
└── Private/
    ├── Core/                    # 仅插件内部的 UE 版本兼容实现
    │   └── SuperToolCompat.h
    ├── Blueprint/               # 蓝图适配层实现
    └── Runtime/                 # 模块生命周期实现

Plugins/SuperTool/Source/SuperToolCore/
├── Public/Core/                 # 独立 Runtime 模块的语言无关契约
└── Private/                     # Core 模块生命周期实现
```

## 依赖方向

```text
Blueprint Adapter ──┐
                    ├── SuperToolCore
Future Verse Adapter ┘
                    └── Shared Contract（需要 UE 反射时）
```

Core 不得依赖 `UBlueprintFunctionLibrary`、`UBlueprintAsyncActionBase`、动态蓝图委托或蓝图专用 Actor。蓝图层负责参数转换、对象生命周期和事件广播；未来 Verse 层负责 Verse 类型、异步任务和事件的映射。

`SuperToolCore` 已经是独立的 Unreal Runtime 模块。未来适配器可以只依赖它，不必加载蓝图适配层。

## 兼容性策略

- 现有 `#include "FileTool.h"` 等路径继续有效，根目录头文件只是转发头。
- 现有蓝图类名、节点名、枚举和 Actor 不改变。
- 路径解析统一由 `Core/SuperToolPath.h` 提供，避免不同适配层出现 ProjectDir/LaunchDir 行为差异。
- UDP/TCP/串口共用 `Core/SuperToolDataFormat.h`，核心编码逻辑不再依赖 UDP 蓝图头文件。
- `SuperToolDataFormat.h` 使用模板接收现有 `EUDPDataFormat`，因此当前蓝图 API 无需破坏性修改。

## 未来 Verse 接入规则

1. 新建 Verse 适配层，依赖 `Core/` 与 `Shared/`，不要依赖 `Blueprint/`。
2. 优先暴露 JSON、CSV、路径、编码和 HTTP 等无 UObject 依赖能力。
3. 使用统一的操作状态：`Idle`、`Running`、`Succeeded`、`Failed`、`TimedOut`、`Canceled`。
4. 文件、串口、Win32 窗口和外部进程能力必须经过平台/沙盒能力检查，不能默认认为 Verse 可用。
5. Verse API 稳定后，再增加对应模块或引擎官方要求的注册描述，不在当前版本伪造 Verse 绑定。
