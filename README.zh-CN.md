# Super Tool

**为虚幻引擎打造的蓝图可用运行时工具集。**

[![Version](https://img.shields.io/badge/version-4.5.1-blue)](Plugins/SuperTool/SuperTool.uplugin)
[![Engine](https://img.shields.io/badge/engine-UE%205.1-lightgrey)](SuperToolDev.uproject)
[![Platform](https://img.shields.io/badge/platform-Win64-informational)](Plugins/SuperTool/SuperTool.uplugin)

**语言：** 简体中文 · [English](README.en.md) · [返回入口](README.md)

![Super Tool](Marketing/Hero/super-tool-readme-preview-1200x675.png)

---

## 1. 简介

Super Tool 是一款面向虚幻引擎开发者的实用工具插件。它把四类常用的运行时能力封装为蓝图节点：UDP 通信、外部文件加载、窗口控制、INI 配置。所有功能均由 C++ 实现，通过蓝图函数库（`UBlueprintFunctionLibrary`）和一个可直接放置到关卡中的 Actor 暴露给蓝图，无需编写 C++ 即可调用。

本仓库同时包含**插件本体**与**开发工程**：

- `Plugins/SuperTool` —— 插件本体，可复制到任意 UE 5.1 项目使用；
- `SuperToolDev.uproject` —— 开发工程，用于编译插件、运行测试关卡和演示蓝图。

插件的分层结构、兼容性策略和未来 Verse 适配约定见：[ARCHITECTURE.zh-CN.md](ARCHITECTURE.zh-CN.md)。

当前插件由两个 Runtime 模块组成：`SuperToolCore` 提供语言无关的公共契约，`SuperTool` 提供完整的蓝图节点与 Actor 适配层。

---

## 2. 功能总览

| 模块 | 蓝图入口 | 说明 |
|---|---|---|
| **UDP 通信** | Actor `UDP` | 创建 UDP 接收端、发送数据报（含广播与事件模式）；支持 UTF-8 / ANSI / ASCII / HEX 四种数据格式 |
| **TCP 通信** | Actor `TCPClient` | 轻量非阻塞 TCP 客户端，支持异步 DNS、Raw / 按行分帧、发送队列与蓝图事件 |
| **WebSocket 通信** | Actor `WebSocketClient` | 基于引擎 `WebSockets` 模块提供连接、断开、UTF-8 文本收发与蓝图事件 |
| **HTTP 客户端** | 异步节点 `Send HTTP Request` / `Download File HTTP` | 无需放置 Actor，在任意蓝图中发送异步 HTTP/HTTPS 请求（GET/POST/PUT/DELETE/PATCH/HEAD）与带进度的文件下载 |
| **JSON 工具** | 函数库 `JsonTool` | 校验、格式化 JSON，支持点号路径与数组下标（如 `items[0].title`）读写、删除字段及 Map 转 JSON |
| **外部文件加载** | 函数库 `FileTool` | 运行时加载 PNG / JPG / JPEG 为 `Texture2D`、读写 TXT、存在检查、目录列举及按文件名配对排序加载（支持相对与绝对路径） |
| **窗口控制** | 函数库 `WindowTool` | 运行时读取与设置游戏窗口的位置、尺寸、标题、置顶、最小化/最大化/还原及查询显示器数量 |
| **INI 配置** | 函数库 `ConfigLibrary` | 读写 INI 配置文件（支持 String/Int/Float/Bool、存在检查与删除键，兼容相对与绝对路径） |
| **系统工具** | 函数库 `SystemTool` | 剪贴板读写、启动外部进程、打开网页/文件夹、读取命令行参数与环境变量、Unix 时间戳、主机名与 Base64 编解码 |

### 2.1 UDP 通信

`UDP` 是一个可放置的 Actor，节点位于蓝图分类 `SuperTool|UDP`。

| 节点 | 说明 |
|---|---|
| `Start UDP Receiver` | 绑定指定端口开始接收。参数：`Socket Name`、`Listen Port`。重复调用会先关闭旧 Socket 再重建 |
| `Stop UDP Receiver` | 关闭并释放接收 Socket；Actor 结束播放（`EndPlay`）时也会自动调用 |
| `Receive UDP` | 读取**一个**数据报并转换为字符串。参数：`Data Format`；输出：`Out String`。无数据时返回 `false` |
| `Send UDP` | 发送字符串数据。参数：`Message`、`Target IP`、`Target Port`、`Data Format` |
| `Is Listening` | 只读属性，表示接收端是否处于监听状态 |

> **重要：接收采用轮询模型。** 接收 Socket 是非阻塞的，`Receive UDP` 每次调用只尝试读取一个数据报，读到数据返回 `true`，没有数据立即返回 `false`。因此需要在 `Event Tick` 或 `Set Timer by Event` 中**持续调用**该节点，并在一个 Tick 内循环调用直到返回 `false`，才能及时清空接收缓冲区。

支持的数据格式：`UTF-8`、`ANSI`、`ASCII`、`HEX`（十六进制字符串，输出形如 `01 0A FF`，输入按空格分隔的两位十六进制）。

### 2.2 外部文件加载

函数库 `FileTool`，节点位于蓝图分类 `SuperTool|File`。除 `Load Texture From File` 接收**绝对路径**外，其余接口的路径均以 `FPaths::ProjectDir()` 为基准（编辑器下是 `.uproject` 所在目录；打包后通常为可执行文件所在目录）。

| 节点 | 说明 |
|---|---|
| `Read Text` | 读取单个 TXT 文件，返回字符串；支持相对路径与绝对路径，文件不存在时返回空字符串 |
| `Write Text` | 写入 UTF-8 文本到文件（自动创建父目录），支持覆盖或追加，返回是否成功 |
| `Does File Exist` | 检查指定相对路径或绝对路径的文件是否存在 |
| `List Files In Folder` | 按字母顺序递归或非递归列出目录内匹配通配符（如 `*.png`）的文件路径 |
| `Load All External Texts` | 递归读取文件夹内所有 `*.txt`（按路径排序），返回字符串数组 |
| `Load Texture From File` | 从**绝对路径**加载图片为 `Texture2D` |
| `Save Texture To PNG` | 将内存中的 `Texture2D`（`PF_B8G8R8A8`）导出为本地 PNG 图片文件（自动创建父目录） |
| `Load Single External Image As Texture` | 加载单张图片为 `Texture2D`（支持相对与绝对路径） |
| `Load All External Images` | 递归加载文件夹内所有 `*.png` / `*.jpg` / `*.jpeg`（按路径排序），返回 `Texture2D` 数组 |
| `Load All External Images And Texts` | 按**文件名（不含扩展名）**配对图片与 TXT 并按文件名排序，返回 `FDataStructure` 数组 |

`FDataStructure` 结构：`Title`（文件名）、`Content`（TXT 内容）、`Image`（对应的 `Texture2D`）。

> 注意：批量接口返回的是数组，**不保证按文件名排序**（内部使用 `TSet` 合并键值）。如需固定顺序，请在蓝图中自行排序。

### 2.3 窗口控制

函数库 `WindowTool`，节点位于蓝图分类 `SuperTool|Window`。

| 节点 | 说明 |
|---|---|
| `Set Window Position` | 设置窗口左上角坐标（`Pos X`、`Pos Y`） |
| `Set Window Size` | 设置窗口宽高（`Width`、`Height`） |
| `Get Window Position` | 返回窗口左上角坐标（`FVector2D`） |
| `Get Window Size` | 返回窗口尺寸（`FVector2D`） |
| `Set Window Title` | 动态修改游戏窗口标题 |
| `Set Window Always On Top` | 设置游戏窗口是否始终置顶（Win64） |
| `Minimize Window` / `Maximize Window` / `Restore Window` | 最小化、最大化或还原游戏窗口 |
| `Get Display Monitor Count` | 获取当前已连接的显示器数量 |
| `Get Display Monitors` | 获取所有已连接显示器的名称、原生分辨率、工作区坐标/尺寸与是否主屏 |
| `Move Window To Monitor` | 将游戏窗口移动到指定索引的显示器，可选自动铺满该显示器工作区 |

该功能通过引擎主窗口（`SWindow`）实现，适用于窗口化运行场景（如多屏拼接、异形屏、固定位置的展示机）。独占全屏模式下窗口不可移动。

### 2.4 INI 配置

函数库 `ConfigLibrary`，节点位于蓝图分类 `SuperTool|Config`。

| 节点 | 说明 |
|---|---|
| `Read Config` | 参数：`File Name`、`Section`、`Key`、`Default Value`；文件或键不存在时返回 `Default Value` |
| `Write Config` / `Write Config (Checked)` | 写入配置字符串，自动创建父目录与文件；`Checked` 版本返回 `bool` 反馈写盘结果 |
| `Read Config Int` / `Float` / `Bool` | 按类型读取 INI 配置值并支持默认值回退 |
| `Write Config Int` / `Float` / `Bool` | 按类型写入 INI 配置值并返回是否成功 |
| `Has Config Key` / `Remove Config Key` | 检查指定键是否存在，或从配置文件中移除该键 |

路径规则：编辑器下为项目目录（`FPaths::ProjectDir()`），打包后为可执行文件目录（`FPaths::LaunchDir()`）。

### 2.5 HTTP 客户端

异步蓝图节点，位于蓝图分类 `SuperTool|HTTP`，可在任意蓝图（含 Widget / Actor / 关卡蓝图）中直接调用，无需放置 Actor：

| 节点 | 说明 |
|---|---|
| `Send HTTP Request` | 发送异步 HTTP/HTTPS 请求（支持 `GET` / `POST` / `PUT` / `DELETE` / `PATCH` / `HEAD`、自定义 Headers、请求体与超时），提供 `OnSuccess`（含状态码、响应体、响应头）与 `OnFailed` 引脚 |
| `Download File HTTP` | 异步下载远程文件到本地磁盘（自动创建父目录，支持相对与绝对路径），提供 `OnProgress`、`OnSuccess`、`OnFailed` 引脚 |

#### 2.5.1 统一异步结果

HTTP 请求、HTTP 文件/图片下载、外部图片异步加载和异步执行命令节点现在都提供统一结果事件：

- HTTP 与文件节点：`OnCompleted`
- 外部命令节点：`OnResult`（因为该节点已有旧版 `OnCompleted` 输出事件）

统一结果结构 `FSuperToolAsyncResult` 包含 `Status`、`Code`、`ErrorMessage` 和 `bSuccess`。其中 `Status` 可用于区分 `Succeeded`、`Failed`、`TimedOut` 和 `Canceled`；`Code` 在 HTTP 节点中是 HTTP 状态码，在命令节点中是进程退出码。原有 `OnSuccess`、`OnFailed` 和命令节点旧版 `OnCompleted` 事件保持不变，已有蓝图无需修改。

### 2.6 JSON 工具

函数库 `JsonTool`，节点位于蓝图分类 `SuperTool|JSON`，支持点号嵌套路径与数组下标（如 `user.profile.name`、`items[0].title`）：

| 节点 | 说明 |
|---|---|
| `Is Valid JSON` / `Format JSON` | 校验 JSON 合法性；美化（带缩进）或压缩为单行 |
| `Has JSON Field` | 检查指定路径字段是否存在 |
| `Get JSON String` / `Int` / `Float` / `Bool` / `Array` | 按路径读取对应类型值（子对象/数组可自动序列化为紧凑 JSON 字符串；`Get JSON Array` 路径留空可读取根级数组） |
| `Set JSON String` / `Int` / `Float` / `Bool` | 按路径写入或新增字段（空输入默认从 `{}` 构建，中间对象自动创建） |
| `Remove JSON Field` | 删除指定路径字段 |
| `Make JSON From Map` | 将 `Map<String, String>` 快速构建为 JSON 对象字符串 |

### 2.7 系统工具

函数库 `SystemTool`，节点位于蓝图分类 `SuperTool|System`：

| 节点 | 说明 |
|---|---|
| `Copy Text To Clipboard` / `Paste Text From Clipboard` | 读写系统剪贴板文本 |
| `Launch External Process` | 非阻塞启动外部可执行程序，支持参数与隐藏窗口并返回进程 ID |
| `Open URL In Browser` / `Open Folder In Explorer` | 在默认浏览器打开 `http://`/`https://` 链接，或在资源管理器打开指定文件夹 |
| `Get Command Line Argument` / `Has Command Line Flag` | 读取 `-Key=Value` 启动参数与 `-Flag` 启动开关（适合展厅多机启动配置） |
| `Get Environment Variable` | 读取系统环境变量 |
| `Get Unix Timestamp (Seconds)` / `(Milliseconds)` / `Get Formatted Local Time` | 获取 UTC Unix 时间戳（秒/毫秒）及自定义格式本地时间 |
| `Get Machine Name` / `Get Project Or Launch Directory` | 获取本机主机名与统一运行时基准目录 |
| `Base64 Encode` / `Base64 Decode` | UTF-8 文本与 Base64 双向编解码 |

### 2.8 串口通信

`ASerialPort` 是基于 Win32 串口 API 的 Blueprint Actor，继承关系为 `ASerialPort -> ASuperToolActor -> AActor`。

除了原有的打开、关闭、收发数据和事件接收外，现在还支持：

- COM 端口枚举及设备描述、硬件 ID 查询；
- 波特率、数据位、停止位、None/Odd/Even/Mark/Space 校验；
- 无流控、软件 XON/XOFF、硬件 RTS/CTS 流控；
- 超时设置与查询；
- 原始字节、字符串、单行、多行读取；
- 输入/输出缓冲区分别清空或同时清空；
- Break、RTS、DTR 控制；
- CTS、DSR、RI、CD 线路状态查询；
- 打开、关闭、数据接收和错误事件。

`Open Serial Port` 保持原有参数和行为；需要流控时使用 `Open Serial Port Advanced`。

### 2.9 蓝图类层级与节点识别

SuperTool 的蓝图类会在编辑器中显示明确的工具名称，便于从“新建蓝图类 → 所有类”或右键节点搜索中识别：

| SuperTool 类 | 继承自 | 创建方式 |
|---|---|---|
| `AUDP` / `ATCPClient` / `AWebSocketClient` / `ASerialPort` / `AFileWatcher` | `ASuperToolActor` → `AActor` | 新建蓝图类、放置到关卡或 Spawn Actor |
| `UFileTool` / `UJsonTool` / `UCSVTool` / `UQRCodeTool` / `UWindowTool` / `UConfigLibrary` / `USystemTool` | `UBlueprintFunctionLibrary` | 在任意蓝图中直接搜索函数节点 |
| `UHTTPRequestAsyncAction` / `UHTTPDownloadFileAsyncAction` / `UHTTPDownloadImageAsyncAction` / `ULoadTextureFromFileAsyncAction` / `UExecuteCommandAsyncAction` | `UBlueprintAsyncActionBase` | 在任意蓝图中搜索异步节点 |

所有公开类和节点的说明均采用“中文在上、英文在下”的悬停提示格式，不依赖 UE 本地化资源。

---

## 3. 功能展示

![Super Tool 功能总览](Marketing/Hero/super-tool-hero-1600x900.png)

<p align="center">
  <img src="Marketing/Thumbnail/super-tool-thumbnail-1440x1080.png" width="720" alt="Super Tool 产品展示图">
</p>

---

## 4. 支持的引擎版本与平台

| 项目 | 值 |
|---|---|
| 引擎版本 | **Unreal Engine 5.1**（`SuperToolDev.uproject` 的 `EngineAssociation` 为 `5.1`） |
| 支持平台 | **Win64**（`SuperTool.uplugin` 中模块 `PlatformAllowList` 仅包含 `Win64`） |
| 插件版本 | **4.5.1**（以 `Plugins/SuperTool/SuperTool.uplugin` 为准） |
| 模块类型 | Runtime |

插件基于 UE 5.1 开发，代码本身使用了 5.1 时代的 API。**本项目尚未在 UE 5.2 / 5.3 / 5.4 / 5.5 等更高版本上做过验证**，如需在高版本使用请自行编译测试。

---

## 5. 安装方式

插件以**源码形式**分发，本仓库不提供预编译二进制文件。

### 5.1 作为其他项目的插件

1. 将 `Plugins/SuperTool` 整个目录复制到你的项目根目录下的 `Plugins/` 中（若不存在则新建）。
2. 在你的 `.uproject` 中启用插件：

   ```json
   "Plugins": [
       { "Name": "SuperTool", "Enabled": true }
   ]
   ```

3. 重新生成项目文件并编译（或直接启动编辑器，按提示编译缺失模块）。
4. 编译完成后，蓝图节点会出现在 `SuperTool` 分类下。

### 5.2 使用本仓库的开发工程

由于仓库忽略了 `Binaries`、`Intermediate` 等本地编译产物，**首次克隆后直接双击 `SuperToolDev.uproject` 会提示缺少模块**，需要先编译：

1. 右键 `SuperToolDev.uproject` → **Generate Visual Studio project files**。
2. 打开生成的 `SuperToolDev.sln`，配置选择 **Development Editor**、平台 **Win64**，编译 `SuperToolDev` 项目。
3. 编译成功后双击 `SuperToolDev.uproject` 即可打开编辑器，或在 VS 中按 `F5` 启动调试。

---

## 6. 目录结构

```text
super-tool/
├── Config/                     # 开发工程的引擎/输入配置
├── Content/                    # 开发工程资产（测试关卡、演示蓝图）
│   ├── Blueprints/
│   │   └── BP_SuperTool_UDP.uasset
│   └── Levels/
│       ├── Map_Default.umap
│       └── Map_SuperToolTest.umap
├── Marketing/                  # 产品宣传素材（非插件运行时资源）
│   ├── Icon/                   # 产品图标
│   ├── Hero/                   # 主视觉与 README 预览图
│   ├── Thumbnail/              # 产品展示图与商城缩略图
│   ├── Screenshots/            # 真实编辑器/蓝图截图（待补充）
│   └── Source/                 # 原始素材（未经压缩与裁切）
├── Plugins/
│   └── SuperTool/              # ★ 插件本体
│       ├── Config/
│       ├── Resources/          # 插件图标（Icon128.png）
│       ├── Source/SuperTool/   # C++ 源码
│       └── SuperTool.uplugin
├── Source/
│   └── SuperToolDev/           # 开发工程的主游戏模块
├── .editorconfig
├── .gitignore
├── .vsconfig
├── README.md                   # 入口（中英双语）
├── README.zh-CN.md             # 完整中文文档
├── README.en.md                # 完整英文文档
├── SuperToolDev.png            # 开发工程缩略图
└── SuperToolDev.uproject       # 开发工程
```

---

## 7. 示例工程说明

`SuperToolDev` 是插件的开发与验证工程，本身**不是**插件产品的一部分：

- `Content/Levels/Map_Default.umap`：默认启动关卡；
- `Content/Levels/Map_SuperToolTest.umap`：功能测试关卡，其中放置了 `BP_SuperTool_UDP` 的实例；
- `Content/Blueprints/BP_SuperTool_UDP.uasset`：`UDP` Actor 的蓝图子类，可用于演示收发流程。

---

## 8. 版本与更新记录

| 版本 | 说明 |
|---|---|
| 4.5.1 | 当前版本。包含 UDP 通信、外部文件加载、窗口控制、INI 配置四个模块 |

更早的版本记录未随本仓库独立化一并迁移。

---

## 9. 常见问题

**Q：双击 `SuperToolDev.uproject` 提示找不到模块 / 模块无法加载？**
A：仓库不含编译产物，需要先生成项目文件并编译，见 5.2。

**Q：`Receive UDP` 一直返回 `false`？**
A：这是设计行为。接收是非阻塞轮询模型：没有数据时立即返回 `false`。请在 Tick 或定时器中反复调用，并在一次 Tick 内循环调用直到返回 `false`。另外请确认端口已被 `Start UDP Receiver` 成功绑定、发送端 IP/端口正确、防火墙未拦截。

**Q：打包后读不到外部文件？**
A：`FileTool` 的相对路径以 `FPaths::ProjectDir()` 为基准，打包后通常是可执行文件所在目录。请把资源文件随包部署到该目录下（或使用绝对路径接口）。

**Q：打包后 INI 写到了哪里？**
A：`ConfigLibrary` 在非编辑器环境下使用 `FPaths::LaunchDir()`，即 exe 所在目录。

**Q：修改了 C++ 代码要怎么生效？**
A：仅改 `.cpp` 时可用 Live Coding（`Ctrl + Alt + F11`）热编译；**修改头文件**（新增/改动 `UFUNCTION`、`UPROPERTY`）会改变反射信息，建议关闭编辑器后重新编译再启动。

**Q：支持 Linux / macOS / 主机平台吗？**
A：插件的模块白名单只有 `Win64`，其他平台未声明支持，也未经验证。

---

## 10. 许可证与商业授权

- 本仓库**未附带** `LICENSE` 文件，GitHub 上亦未声明仓库级许可证。
- `Plugins/SuperTool/Source/SuperTool/Private/SuperTool.cpp` 与 `Public/SuperTool.h` 两个文件头部包含 **MIT 许可声明**（Copyright © 2025 Vino），其余源文件未单独标注许可证。
- 插件的**商业分发与授权以 FAB 商品页为准**：https://fab.com/s/8cc2582d9a39

如需在商业项目中集成，请以 FAB 商品页的授权条款为准。

---

## 11. 链接

- **FAB 商品页**：https://fab.com/s/8cc2582d9a39
- **在线文档**：https://exclusive-hugger-d24.notion.site/Plugin-Super-Tool-1c3e83383f2380e0a803dc73cbeed6b5
- **问题反馈**：https://github.com/vino3dx/super-tool/issues
- **作者主页**：https://vinofx.com
- **GitHub**：https://github.com/vinceofx
