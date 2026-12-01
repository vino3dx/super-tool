# Super Tool 使用手册（简体中文）

> **语言导航：** **简体中文** · [English](HELP.en.md) · [返回主页 README](README.md)

[![Version](https://img.shields.io/badge/Version-5.0.1-2563eb)](Plugins/SuperTool/SuperTool.uplugin)
[![Engine](https://img.shields.io/badge/Unreal%20Engine-5.0.3%20--%205.9%2B-334155)](Plugins/SuperTool/SuperTool.uplugin)
[![Platform](https://img.shields.io/badge/Platform-Win64-0ea5e9)](Plugins/SuperTool/SuperTool.uplugin)

---

## 目录

1. [简介与适用场景](#1-简介与适用场景)
2. [环境要求与安装](#2-环境要求与安装)
3. [网络通信模块](#3-网络通信模块)
   - [3.1 UDP 通信（AUDP）](#31-udp-通信audp)
   - [3.2 TCP 客户端（ATCPClient）](#32-tcp-客户端atcpclient)
   - [3.3 WebSocket 客户端（AWebSocketClient）](#33-websocket-客户端awebsocketclient)
   - [3.4 HTTP 客户端（异步蓝图节点）](#34-http-客户端异步蓝图节点)
4. [数据解析模块](#4-数据解析模块)
   - [4.1 JSON 工具（UJsonTool）](#41-json-工具ujsontool)
   - [4.2 CSV 工具（UCSVTool）](#42-csv-工具ucsvtool)
5. [文件与媒体模块](#5-文件与媒体模块)
   - [5.1 外部文件与图像工具（UFileTool）](#51-外部文件与图像工具ufiletool)
6. [配置、窗口与系统模块](#6-配置窗口与系统模块)
   - [6.1 INI 配置管理（UConfigLibrary）](#61-ini-配置管理uconfiglibrary)
   - [6.2 窗口与多屏控制（UWindowTool）](#62-窗口与多屏控制uwindowtool)
   - [6.3 系统与进程工具（USystemTool）](#63-系统与进程工具usystemtool)
7. [典型应用场景示例](#7-典型应用场景示例)
8. [打包与运行注意事项](#8-打包与运行注意事项)
9. [支持与联系方式](#9-支持与联系方式)

---

## 1. 简介与适用场景

**Super Tool** 是一款专为虚幻引擎（Unreal Engine）蓝图开发者打造的轻量级运行时工具插件。底层全部由高性能 C++ 实现，通过直观的蓝图节点与可直接放置的 Actor 暴露给蓝图，避免在日常项目中重复编写底层 C++。

**特别适合以下场景：**

- 实时可视化、数字孪生、展厅交互与多屏拼接展示
- 外部硬件 / 中控设备联控（UDP / TCP / WebSocket）
- 数据驱动型应用与后端 API 接入（HTTP / JSON / CSV）
- 运行时动态加载外部图片与文本内容（无需重新打包）
- 可配置桌面工具软件与独立游戏原型开发

---

## 2. 环境要求与安装

### 环境要求

- **引擎版本**：Unreal Engine `5.0.3` – `5.9+`（主开发环境为 UE 5.1.1）
- **目标平台**：`Win64`
- **编译环境**（仅源码编译需要）：Visual Studio 2022（勾选「使用 C++ 的游戏开发」）

### 安装步骤

1. 将插件文件夹放入你的项目目录：
   ```text
   YourProject/Plugins/SuperTool
   ```
2. 打开虚幻编辑器。
3. 进入菜单 **Edit → Plugins**，搜索 **`SuperTool`**。
4. 勾选启用并按提示重启编辑器。
5. 在任意蓝图事件图表中右键搜索 **`SuperTool`**，即可看到所有模块分类。

### 演示工程文件

- [点击下载演示文件（Google Drive）](https://drive.google.com/drive/folders/12L-YYYwZrZU2NG2W451nDYHZtAm-7TgJ?usp=drive_link)

---

## 3. 网络通信模块

三个长连接 / 套接字模块（`UDP`、`TCPClient`、`WebSocketClient`）均采用 **Actor** 形态：可直接拖入关卡或通过 `Spawn Actor` 创建，关卡结束或 Actor 销毁时会自动关闭连接并释放 Socket，**无需 Tick，不额外创建后台线程**。

> **通用用法**：创建继承自对应类（`UDP` / `TCPClient` / `WebSocketClient`）的蓝图 Actor → 拖入关卡 → 在 `BeginPlay` 中先 **Assign 绑定事件** → 再调用启动或连接节点。

---

### 3.1 UDP 通信（`AUDP`）

- **蓝图入口**：父类选 `UDP`（Actor）
- **节点分类**：`SuperTool|UDP`
- **支持的数据格式**（`EUDPDataFormat`）：`UTF-8 String`、`ANSI String`、`ASCII String`、`Hex String`（如 `"01 0A FF"` 或 `"010AFF"`）

#### 函数节点

| 节点名称 | 类型 | 说明 |
|---|---|---|
| `Start UDP Receiver` | Callable | 以**轮询模式**绑定本地端口开始接收（`ListenPort = 0` 表示系统自动分配）。重复调用会先关闭旧 Socket |
| `Start UDP Receiver With Events` | Callable | 以**事件模式**启动接收，Actor 内部定时轮询并通过 `On UDP Data Received` 通知蓝图（推荐日常使用） |
| `Stop UDP Receiver` | Callable | 停止监听并释放接收 Socket，同时停止事件轮询；`EndPlay` 时自动调用 |
| `Receive UDP` | Callable | 轮询模式读取 1 个数据报并转为字符串，无数据返回 `false` |
| `Receive UDP Ex` | Callable | 轮询模式读取 1 个数据报，返回状态（`Data` / `No Data` / `Error`）以及发送方 `SenderIP` 与 `SenderPort` |
| `Send UDP` | Callable | 向目标 `TargetIP`（支持广播地址）与 `TargetPort`（1–65535）发送指定格式的数据报 |
| `Get Local UDP Port` | Pure | 获取实际绑定的本地端口，未监听时返回 `0` |
| `Get Last UDP Error` | Pure | 获取最近一次错误信息，成功操作后自动清除 |

#### 属性与事件

| 名称 | 类型 | 说明 |
|---|---|---|
| `bIsListening` | 只读属性 | 接收 Socket 是否已绑定并在监听 |
| `bIsEventMode` | 只读属性 | 当前是否处于事件接收模式 |
| `On UDP Data Received` | 事件 | 事件模式收到数据报时触发，参数：`Message`、`SenderIP`、`SenderPort` |
| `On UDP Error` | 事件 | 发生 UDP 错误时触发，参数：`ErrorMessage` |

> **提示**：日常开发推荐优先使用 **`Start UDP Receiver With Events`** + `On UDP Data Received`，省去手动 Tick 轮询；若使用轮询模式（`Start UDP Receiver`），建议在定时循环中持续调用 `Receive UDP` / `Receive UDP Ex` 直到无数据，避免缓冲区堆积。

---

### 3.2 TCP 客户端（`ATCPClient`）

- **蓝图入口**：父类选 `TCPClient`（Actor）
- **节点分类**：`SuperTool|TCP`
- **消息拆分模式**（`ETCPMessageFraming`）：
  - `None (Raw Stream)`：收到多少字节就立即触发事件（原始字节流）
  - `New Line (LF)`：按换行符 `\n` 拆分，每行触发一次事件（自动去除行尾 `\r`）

#### 函数节点

| 节点名称 | 类型 | 说明 |
|---|---|---|
| `Connect TCP` | Callable | 发起非阻塞连接（支持 IPv4 与异步域名解析，可配 `DataFormat`、`Framing`、`ConnectTimeout`）。重复调用会先断开旧连接 |
| `Disconnect TCP` | Callable | 主动断开连接（不会触发 `On TCP Disconnected`，避免在回调中递归） |
| `Send TCP` | Callable | 发送指定格式数据，可选 `bAppendNewLine` 自动追加 `\n`；若发送缓冲区满会自动排队续发（上限 8 MB） |
| `Is TCP Connected` | Pure | 返回当前是否已建立连接 |
| `Get Last TCP Error` | Pure | 获取最近一次错误信息，成功操作后自动清除 |

#### 属性与事件

| 名称 | 类型 | 说明 |
|---|---|---|
| `bIsConnected` / `bIsConnecting` | 只读属性 | 当前是否已连接 / 正在连接中 |
| `On TCP Connected` | 事件 | TCP 握手建立成功时触发 |
| `On TCP Data Received` | 事件 | 收到数据时触发，参数：`Message` |
| `On TCP Disconnected` | 事件 | 连接被服务端或网络断开时触发，参数：`Reason`（可在此事件中直接重连） |
| `On TCP Error` | 事件 | 连接失败、超时或发生错误时触发，参数：`ErrorMessage` |

---

### 3.3 WebSocket 客户端（`AWebSocketClient`）

- **蓝图入口**：父类选 `WebSocketClient`（Actor）
- **节点分类**：`SuperTool|WebSocket`

#### 函数节点

| 节点名称 | 类型 | 说明 |
|---|---|---|
| `Connect WebSocket` | Callable | 连接 `ws://` 或 `wss://` 服务器，重复调用会先关闭旧连接 |
| `Connect WebSocket With Headers` | Callable | 使用自定义握手请求头（如 `Authorization` Token）和可选子协议 `Protocol` 连接 |
| `Disconnect WebSocket` | Callable | 主动关闭连接（不触发 `On WebSocket Closed`，同时取消自动重连） |
| `Send WebSocket Text` | Callable | 发送 UTF-8 文本消息 |
| `Send WebSocket Bytes` | Callable | 发送原始字节数组（`TArray<uint8>`）二进制帧 |
| `Send WebSocket Hex` | Callable | 解析 HEX 字符串（如 `"01 0A FF"`）并以二进制帧发送 |
| `Set WebSocket Auto Reconnect` | Callable | 配置意外断线或连接失败后的自动重连（`RetryIntervalSeconds` 间隔，`MaxRetryAttempts = 0` 表示无限重试） |
| `Is WebSocket Connected` | Pure | 是否已建立连接 |
| `Get WebSocket URL` | Pure | 获取当前或最近一次连接的 URL |
| `Get Last WebSocket Error` | Pure | 获取最近一次错误信息 |

#### 事件

| 名称 | 说明 |
|---|---|
| `On WebSocket Connected` | 连接建立成功时触发 |
| `On WebSocket Message` | 收到文本消息时触发，参数：`Message` |
| `On WebSocket Closed` | 被服务端或网络关闭时触发，参数：`StatusCode`、`Reason`、`bWasClean` |
| `On WebSocket Error` | 发生连接或通信错误时触发，参数：`ErrorMessage` |
| `On WebSocket Reconnecting` | 自动重连尝试开始前触发，参数：`AttemptNumber` |

---

### 3.4 HTTP 客户端（异步蓝图节点）

- **蓝图入口**：任意蓝图（Actor / Widget / 关卡蓝图）直接搜索调用，**无需放置 Actor**
- **节点分类**：`SuperTool|HTTP`

| 节点名称 | 核心参数 | 输出引脚 | 说明 |
|---|---|---|---|
| `Send HTTP Request` | `URL`、`Headers`、`Method`（GET/POST/PUT/DELETE/PATCH/HEAD）、`Body`、`ContentType`、`TimeoutSeconds` | `OnSuccess`（StatusCode、ResponseBody、ResponseHeaders）<br>`OnFailed`（StatusCode、ErrorMessage、ResponseBody） | 发送异步 HTTP/HTTPS 请求，2xx 触发成功，非 2xx 或网络错误触发失败 |
| `Download File HTTP` | `URL`、`SaveFilePath`、`Headers`、`TimeoutSeconds` | `OnProgress`（BytesReceived、ContentLength、Progress）<br>`OnSuccess`（SavedFilePath、FileSize）<br>`OnFailed`（StatusCode、ErrorMessage） | 异步下载远程文件到本地磁盘，自动创建父目录 |
| `Download Image As Texture` | `URL`、`Headers`、`TimeoutSeconds` | `OnSuccess`（Texture、Width、Height）<br>`OnFailed`（StatusCode、ErrorMessage） | 异步下载网络图片（PNG/JPG/BMP/TGA）并在后台线程解码为 `Texture2D`，不阻塞游戏线程 |

---

## 4. 数据解析模块

### 4.1 JSON 工具（`UJsonTool`）

- **节点分类**：`SuperTool|JSON`
- **路径语法**：支持点号嵌套与数组下标，例如 `user.profile.name`、`items[0].title`。

| 节点名称 | 说明 |
|---|---|
| `Is Valid JSON` | 检查字符串是否为合法 JSON（对象或数组） |
| `Format JSON` | 格式化为带缩进的多行可读文本，或单行紧凑文本 |
| `Has JSON Field` | 检查指定路径字段是否存在 |
| `Get JSON String` / `Int` / `Float` / `Bool` | 按路径读取对应类型的值（若目标为对象/数组，String 节点会自动序列化为紧凑 JSON） |
| `Get JSON Array` | 按路径读取数组为字符串数组（路径留空可读取根级数组） |
| `Get JSON Object Keys` | 获取指定路径对象的所有键名（路径留空获取根对象键名） |
| `Get JSON Array Length` | 获取指定路径数组的长度（路径留空获取根数组长度） |
| `Set JSON String` / `Int` / `Float` / `Bool` | 按路径写入或新增字段（中间对象自动创建，输入空串时自动从 `{}` 开始构建） |
| `Append JSON Array String` | 向指定路径的数组追加字符串元素（不存在时自动创建） |
| `Remove JSON Field` | 移除指定路径的字段 |
| `Make JSON From Map` | 将 `Map<String, String>` 直接构建为 JSON 对象字符串 |

---

### 4.2 CSV 工具（`UCSVTool`）

- **节点分类**：`SuperTool|CSV`
- **数据结构**：`FSuperToolCSVRow`（包含 `TArray<FString> Columns`）
- 符合 **RFC 4180** 标准，正确处理双引号包裹、`""` 转义及单元格内逗号与换行。

| 节点名称 | 说明 |
|---|---|
| `Parse CSV String` | 将 CSV 字符串解析为 `TArray<FSuperToolCSVRow>` |
| `Build CSV String` | 将行列数据序列化为标准 CSV 文本 |
| `Read CSV File` | 从磁盘读取并解析外部 CSV 文件（支持相对与绝对路径） |
| `Write CSV File` | 将行列数据写入 UTF-8 CSV 文件（自动创建父目录，覆盖写入） |
| `Append CSV Row` | 向 CSV 文件末尾追加一行（文件不存在时自动创建，适合数据采集与日志记录） |

---

## 5. 文件与媒体模块

### 5.1 外部文件与图像工具（`UFileTool`）

- **节点分类**：`SuperTool|File`
- **图文配对结构**：`FDataStructure`，包含 `Title`（不含扩展名的文件名）、`Content`（TXT 内容）、`Image`（`UTexture2D`）。
- **路径说明**：支持绝对路径与相对路径（相对路径基准为 `FPaths::ProjectDir()`）。

#### 文本与二进制读写

| 节点名称 | 说明 |
|---|---|
| `Read Text` | 读取 TXT 文本文件内容，文件不存在返回空字符串 |
| `Write Text` | 写入 UTF-8 文本（自动创建父目录），`bAppend` 控制追加或覆盖 |
| `Read File Bytes` / `Write File Bytes` | 读写原始二进制字节数组（`TArray<uint8>`） |

#### 图片加载与导出

| 节点名称 | 说明 |
|---|---|
| `Load Texture From File` | 同步从磁盘路径加载图片为 `Texture2D` |
| `Load Texture From File Async` | **异步节点**：后台线程读盘与解码（PNG/JPG/BMP/TGA），不卡顿游戏线程，输出 `OnSuccess` / `OnFailed` |
| `Load Single External Image As Texture` | 加载单张外部图片为 `Texture2D` |
| `Load All External Images` | 递归加载目录内所有 PNG/JPG/JPEG 图片 |
| `Load All External Texts` | 递归读取目录内所有 TXT 文件 |
| `Load All External Images And Texts` | 按同名规则将图片与 TXT 配对加载为 `TArray<FDataStructure>`（适合图库、展项、对话系统） |
| `Save Texture To PNG` | 将内存中的 `Texture2D`（`PF_B8G8R8A8`）导出为本地 PNG |
| `Save RenderTarget To Image` | 将 `TextureRenderTarget2D` 导出为 PNG 或 JPG（按扩展名自动判断，支持 `bForceOpaqueAlpha` 与 JPG 质量） |

#### 原生系统对话框（编辑器与 Win64 打包后均可用）

| 节点名称 | 说明 |
|---|---|
| `Open File Dialog` | 打开 Windows 原生「打开文件」对话框（支持多选与自定义过滤器，如 `Images (*.png;*.jpg)\|*.png;*.jpg\|All Files\|*.*`） |
| `Save File Dialog` | 打开 Windows 原生「保存文件」对话框 |
| `Open Folder Dialog` | 打开 Windows 原生「选择文件夹」对话框 |

#### 文件与目录管理

| 节点名称 | 说明 |
|---|---|
| `Does File Exist` / `Does Directory Exist` | 检查文件或目录是否存在 |
| `List Files In Folder` | 按字母顺序列出目录内匹配通配符（如 `*.png`）的文件，支持递归 |
| `Copy File` / `Move File` / `Delete File` | 复制、移动/重命名或删除文件（复制与移动自动创建目标父目录） |
| `Create Directory` / `Delete Directory` | 创建目录（递归创建父目录）或删除目录 |
| `Get File Size` / `Get File Modified Time` | 获取文件字节大小（不存在返回 `-1`）或最后修改时间（UTC） |

---

## 6. 配置、窗口与系统模块

### 6.1 INI 配置管理（`UConfigLibrary`）

- **节点分类**：`SuperTool|Config`
- **路径规则**：相对路径在编辑器下对应**项目目录**（`ProjectDir`），打包后对应**可执行文件目录**（`LaunchDir`）；同时支持绝对路径。

| 节点名称 | 说明 |
|---|---|
| `Read Config` / `Write Config` | 读写字符串配置（默认文件名 `Config.ini`），文件或键不存在时返回默认值 |
| `Write Config (Checked)` | 写入字符串配置并返回 `bool` 表示写盘是否成功 |
| `Read Config Int` / `Float` / `Bool` | 按类型读取配置值（Bool 支持 `true/false`、`1/0`、`yes/no`） |
| `Write Config Int` / `Float` / `Bool` | 按类型写入配置值并返回是否成功 |
| `Has Config Key` / `Remove Config Key` | 检查指定键是否存在，或从配置文件中删除该键 |

---

### 6.2 窗口与多屏控制（`UWindowTool`）

- **节点分类**：`SuperTool|Window`
- **显示器信息结构**：`FSuperToolMonitorInfo`（`Name`、`NativeWidth`、`NativeHeight`、`WorkAreaPosition`、`WorkAreaSize`、`bIsPrimary`）

| 节点名称 | 说明 |
|---|---|
| `Get Window Position` / `Set Window Position` | 读取或设置游戏窗口左上角屏幕坐标（`PosX`、`PosY`） |
| `Get Window Size` / `Set Window Size` | 读取或设置游戏窗口宽高（`Width`、`Height`） |
| `Set Window Title` | 动态修改游戏窗口标题 |
| `Set Window Always On Top` | 设置游戏窗口是否始终置顶（Win64） |
| `Minimize Window` / `Maximize Window` / `Restore Window` | 最小化、最大化或还原窗口 |
| `Get Display Monitor Count` | 获取已连接显示器数量 |
| `Get Display Monitors` | 获取所有显示器的分辨率、工作区坐标/尺寸与主屏标识 |
| `Move Window To Monitor` | 将窗口移动到指定索引（从 0 开始）的显示器，可选 `bMatchWorkAreaSize` 自动铺满工作区 |

> **说明**：窗口移动与缩放适用于窗口化 / 无边框窗口模式（如多屏展示机、异形屏）；**独占全屏模式下无法移动窗口**。

---

### 6.3 系统与进程工具（`USystemTool`）

- **节点分类**：`SuperTool|System`

#### 剪贴板、桌面交互与启动信息

| 节点名称 | 说明 |
|---|---|
| `Copy Text To Clipboard` / `Paste Text From Clipboard` | 读写系统剪贴板 UTF-8 文本 |
| `Open URL In Browser` | 使用默认浏览器打开 `http://` 或 `https://` 链接 |
| `Open Folder In Explorer` | 在系统资源管理器中打开指定文件夹 |
| `Get Command Line Argument` / `Has Command Line Flag` | 读取 `-Key=Value` 启动参数或检查 `-Flag` 开关 |
| `Get Environment Variable` | 读取系统环境变量 |
| `Get Machine Name` / `Get Project Or Launch Directory` | 获取本机主机名，或获取当前运行时基准目录 |
| `Get Local IP Addresses` | 获取本机活动网卡的 IPv4 地址列表（可选是否包含 `127.0.0.1`） |

#### 进程控制与异步命令执行

| 节点名称 | 说明 |
|---|---|
| `Launch External Process` | 非阻塞启动外部程序并返回系统 `ProcessId`（支持隐藏窗口） |
| `Execute Command Async` | **异步节点**：后台运行外部命令/脚本（如 `cmd.exe`、`python`、`ffmpeg`），完成后触发 `OnCompleted`（ExitCode、StdOut、StdErr）或 `OnFailed` |
| `Is Process Running` / `Kill Process` | 检查指定 `ProcessId` 是否在运行，或终止该进程（可选终止子进程树） |
| `Is Another Instance Running` | Win64 防多开单实例锁（传入全局唯一的 `UniqueAppName`，首次调用返回 `false` 并持锁直至进程退出） |

#### 时间戳与编解码 / 哈希

| 节点名称 | 说明 |
|---|---|
| `Get Unix Timestamp (Seconds)` / `(Milliseconds)` | 获取当前 UTC Unix 时间戳（秒 / 毫秒） |
| `Get Formatted Local Time` | 格式化本地时间（默认 `%Y-%m-%d %H:%M:%S`） |
| `Base64 Encode` / `Base64 Decode` | UTF-8 文本与 Base64 互转 |
| `URL Encode` / `URL Decode` | URL 百分号编解码 |
| `Compute MD5` / `Compute File MD5` | 计算字符串或本地大文件（分块流式）的小写 32 位 MD5 |
| `Compute SHA256` / `Compute HMAC-SHA256` | 计算 64 位 SHA-256 哈希或 HMAC-SHA256 API 鉴权签名 |

---

## 7. 典型应用场景示例

- **窗口布局记忆（多屏展厅）**
  - 退出时：`Get Window Position` + `Get Window Size` → `Write Config Int` 保存到 `Layout.ini`
  - 启动时：`Read Config Int` → `Set Window Position` + `Set Window Size`（或直接 `Move Window To Monitor`）
- **中控 / 硬件设备联动**
  - 关卡中放置 `UDP` 或 `TCPClient` Actor → `BeginPlay` 绑定接收事件 → 启动监听/连接 → 收到 HEX/文本指令后直接驱动场景动画或 UI
- **动态加载云端图文界面**
  - `Send HTTP Request` 获取接口 JSON → `Get JSON Array` / `Get JSON String` 解析列表 → `Download Image As Texture` 异步加载图片并绑定到 UMG `Image`
- **本地离线内容热更新**
  - 将图文放在运行目录旁 → `Load All External Images And Texts` 一键读取配对 → 动态生成画廊或讲解卡片，客户直接替换文件夹图片即可更新内容，无需重新打包

---

## 8. 打包与运行注意事项

1. **WebSocket / HTTP 打包后域名限制（重要）**
   - UE 在 **Shipping / Test** 打包版本中，底层 `libwebsockets` 与 HTTP 模块可能会校验域名白名单。若连接外部地址被拦截，请在 `Config/DefaultEngine.ini` 中配置允许的域名，或按需启用对应引擎配置：
     ```ini
     [HTTP]
     AllowedDomains=
     ```
     （或在启动参数中添加 `-DisableHttpDomainRestrictions` 用于内网/展厅环境排查。）
2. **相对路径基准目录**
   - `ConfigLibrary` 相对路径在打包后以可执行文件目录（`LaunchDir`）为准；外部文件在打包后请放置到对应的相对位置，或通过 `Get Project Or Launch Directory` 拼接绝对路径。
3. **端口与防火墙**
   - UDP 监听端口不能被其他进程占用；首次运行如弹出 Windows 防火墙提示，请点击「允许访问」。
4. **窗口控制模式**
   - 移动窗口位置与尺寸需要处于 **Windowed（窗口化）** 或 **Windowed Fullscreen（无边框窗口）** 模式，独占全屏下无效。

---

## 9. 支持与联系方式

- **官方网站**：https://vinofx.com
- **Fab 商城**：https://fab.com/s/8cc2582d9a39
- **联系邮箱**：vino3dx@gmail.com
- **问题反馈**：https://github.com/vino3dx/super-tool/issues
- **演示文件**：[Google Drive 下载](https://drive.google.com/drive/folders/12L-YYYwZrZU2NG2W451nDYHZtAm-7TgJ?usp=drive_link)
