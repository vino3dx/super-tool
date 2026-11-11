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

---

## 2. 功能总览

| 模块 | 蓝图入口 | 说明 |
|---|---|---|
| **UDP 通信** | Actor `UDP` | 创建 UDP 接收端、发送数据报；支持 UTF-8 / ANSI / ASCII / HEX 四种数据格式 |
| **外部文件加载** | 函数库 `FileTool` | 运行时从磁盘加载 PNG / JPG / JPEG 为 `Texture2D`，读取 TXT 文本，支持按文件名配对批量加载 |
| **窗口控制** | 函数库 `WindowTool` | 运行时读取与设置游戏窗口的位置、尺寸 |
| **INI 配置** | 函数库 `ConfigLibrary` | 读写 INI 配置文件，编辑器下定位项目目录，打包后定位可执行文件目录 |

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
| `Read Text` | 读取单个 TXT 文件，返回字符串；文件不存在时返回空字符串 |
| `Load All External Texts` | 递归读取文件夹内所有 `*.txt`，返回字符串数组 |
| `Load Texture From File` | 从**绝对路径**加载图片为 `Texture2D` |
| `Load Single External Image As Texture` | 从项目相对路径加载单张图片为 `Texture2D` |
| `Load All External Images` | 递归加载文件夹内所有 `*.png` / `*.jpg` / `*.jpeg`，返回 `Texture2D` 数组 |
| `Load All External Images And Texts` | 按**文件名（不含扩展名）**把图片与 TXT 配对，返回 `FDataStructure` 数组 |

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

该功能通过引擎主窗口（`SWindow`）实现，适用于窗口化运行场景（如多屏拼接、异形屏、固定位置的展示机）。独占全屏模式下窗口不可移动。

### 2.4 INI 配置

函数库 `ConfigLibrary`，节点位于蓝图分类 `SuperTool|Config`。

| 节点 | 说明 |
|---|---|
| `Read Config` | 参数：`File Name`、`Section`、`Key`、`Default Value`；文件或键不存在时返回 `Default Value` |
| `Write Config` | 参数：`File Name`、`Section`、`Key`、`Value`；文件不存在会自动创建并写盘 |

路径规则：编辑器下为项目目录（`FPaths::ProjectDir()`），打包后为可执行文件目录（`FPaths::LaunchDir()`）。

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
