<div align="center">

# Super Tool

**Blueprint-ready runtime utility toolkit for Unreal Engine.**
**为虚幻引擎打造的蓝图可用运行时工具箱。**

[![Version](https://img.shields.io/badge/Version-4.6.0-2563eb?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)
[![Engine](https://img.shields.io/badge/Unreal%20Engine-5.0.3%20--%205.9%2B-334155?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)
[![Platform](https://img.shields.io/badge/Platform-Win64-0ea5e9?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)

<br/>

## 📖 [完整帮助文档（简体中文）](HELP.zh-CN.md) &nbsp;&nbsp;|&nbsp;&nbsp; [Full Documentation (English)](HELP.en.md)

<br/>

![Super Tool](Marketing/Hero/super-tool-readme-preview-1200x675.png)

</div>

---

## What is Super Tool / 项目简介

**Super Tool** is a lightweight C++-powered Blueprint utility toolkit for Unreal Engine. Complex runtime capabilities—network communication, data parsing, external file & image loading, multi-monitor window control, and desktop system utilities—are implemented in clean C++ and exposed as simple, intuitive Blueprint nodes.

**Super Tool** 是一款面向虚幻引擎开发者的轻量级运行时工具插件。核心理念是 **「复杂功能由 C++ 实现，简单直观的蓝图节点负责使用」**，无需重复造轮子，即可在蓝图中快速完成网络通信、数据解析、外部资源加载、窗口控制与系统交互。

> 本仓库同时包含 **插件本体**（`Plugins/SuperTool`）与 **开发测试工程**（`SuperToolDev.uproject`）。
> This repository contains both the **plugin** (`Plugins/SuperTool`) and the **development/test project** (`SuperToolDev.uproject`).

---

## Core Modules / 核心模块总览

| Category / 分类 | Module / 模块 | Blueprint Entry / 蓝图入口 | Highlights / 核心能力 |
|---|---|---|---|
| **Network<br>网络通信** | **UDP** | Actor `AUDP` | 轮询与事件双模式收发、广播、UTF-8 / ANSI / ASCII / HEX 编解码 |
| | **TCP Client** | Actor `ATCPClient` | 轻量非阻塞连接、异步 DNS、Raw / 按行分帧、发送队列与蓝图事件 |
| | **WebSocket Client** | Actor `AWebSocketClient` | 自定义握手头与子协议、文本 / 二进制 / HEX 发送、自动断线重连 |
| | **HTTP Client** | Async Nodes (`SuperTool\|HTTP`) | 异步 HTTP/HTTPS 请求、带进度文件下载、异步下载图片为 `Texture2D` |
| **Data<br>数据解析** | **JSON** | Library `UJsonTool` | 校验/格式化、点号路径与数组下标读写（如 `items[0].title`）、键遍历与数组追加 |
| | **CSV** | Library `UCSVTool` | 符合 RFC 4180 的外部 CSV 解析、序列化、读写与追加行 |
| **Files & Media<br>文件与媒体** | **File & Image** | Library `UFileTool` + Async Node | 原生打开/保存/文件夹对话框、文件与目录管理、异步图片加载、`Texture2D` / `RenderTarget` 导出、图文配对加载 |
| **Desktop<br>桌面与系统** | **INI Config** | Library `UConfigLibrary` | 读写 String / Int / Float / Bool 配置，自动适配编辑器与打包后路径 |
| | **Window Control** | Library `UWindowTool` | 窗口位置/尺寸/标题/置顶/最小化最大化还原、多显示器查询与跨屏移动 |
| | **System & Process** | Library `USystemTool` + Async Node | 剪贴板、异步命令执行与输出捕获、进程管理、防多开锁、MD5 / SHA256 / HMAC / Base64 / URL 编解码、本机 IP |

👉 查看每个模块的完整节点说明、参数表与使用示例，请前往 **[完整帮助文档（简体中文）](HELP.zh-CN.md)** 或 **[Full Documentation (English)](HELP.en.md)**。

---

## Requirements / 运行环境

- **Unreal Engine**: `5.0.3` – `5.9+`（开发验证环境为 UE 5.1.1）
- **Platform**: `Win64`
- **Compiler** (source build only / 仅源码编译需要): Visual Studio 2022（C++ 游戏开发工作负载）

---

## Quick Start / 快速开始

1. 将 `Plugins/SuperTool` 复制到你的项目目录 `YourProject/Plugins/SuperTool`。
2. 打开虚幻编辑器，前往 **Edit → Plugins**，搜索 **Super Tool** 并勾选启用，按提示重启编辑器。
3. 在蓝图中右键搜索 **`SuperTool`** 即可找到所有分类下的节点；网络 Actor（`UDP` / `TCPClient` / `WebSocketClient`）可直接拖入关卡或通过 `Spawn Actor` 生成使用。

---

## Links & Support / 相关链接与支持

- **Documentation / 帮助文档**：[简体中文手册 (HELP.zh-CN.md)](HELP.zh-CN.md) · [English Manual (HELP.en.md)](HELP.en.md)
- **Fab Marketplace / 商城页面**：https://fab.com/s/8cc2582d9a39
- **Demo Files / 演示工程文件**：[Google Drive](https://drive.google.com/drive/folders/12L-YYYwZrZU2NG2W451nDYHZtAm-7TgJ?usp=drive_link)
- **Website / 官网**：https://vinofx.com
- **Email / 联系邮箱**：vino3dx@gmail.com
- **Issues / 问题反馈**：https://github.com/vino3dx/super-tool/issues

---

## License / 授权说明

Commercial licensing of the Super Tool plugin is governed by its [Fab product page](https://fab.com/s/8cc2582d9a39).
本插件的商业授权与使用条款以 [Fab 商品页](https://fab.com/s/8cc2582d9a39) 为准。
