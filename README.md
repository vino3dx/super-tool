<div align="center">

<a id="english"></a>

# Super Tool

**Blueprint-ready runtime utilities for Unreal Engine.**

[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.0%2B-334155?style=for-the-badge&logo=unrealengine&logoColor=white)](Plugins/SuperTool/SuperTool.uplugin)
[![Platform](https://img.shields.io/badge/Platform-Windows-0ea5e9?style=for-the-badge&logo=windows&logoColor=white)](Plugins/SuperTool/SuperTool.uplugin)
[![C++](https://img.shields.io/badge/Language-C%2B%2B-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](Plugins/SuperTool/SuperTool.uplugin)
[![Blueprint](https://img.shields.io/badge/Blueprint-Ready-2563eb?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)
[![Runtime](https://img.shields.io/badge/Plugin-Runtime-7c3aed?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)
[![Networking](https://img.shields.io/badge/Networking-UDP%20%7C%20TCP%20%7C%20WebSocket-0891b2?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)
[![License](https://img.shields.io/badge/License-Commercial-f59e0b?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)

[👉 **Get Super Tool on FAB Marketplace**](https://fab.com/s/8cc2582d9a39)

[English](#english) · [简体中文](#中文)

![Super Tool](Marketing/Hero/super-tool-readme-preview-1200x675.png)

</div>

Super Tool is a lightweight C++ utility plugin for Unreal Engine. It exposes practical runtime capabilities as clean, easy-to-use Blueprint nodes, so you can build networked tools, data pipelines, desktop utilities, and interactive applications without writing repetitive C++.

This repository contains the plugin (`Plugins/SuperTool`) and its development/test project (`SuperToolDev.uproject`).

## Features

| Category | Blueprint entry point | Highlights |
|---|---|---|
| UDP | Actor `AUDP` | Polling and event-based communication, broadcast, UTF-8 / ANSI / ASCII / HEX |
| TCP | Actor `ATCPClient` | Non-blocking connection, async DNS, raw or line-based framing, send queue, reconnect |
| WebSocket | Actor `AWebSocketClient` | Custom handshake headers and subprotocols, text / binary / HEX messages, reconnect |
| HTTP | Async nodes under `SuperTool\|HTTP` | Async HTTP/HTTPS requests, progress-aware file downloads, image downloads to `Texture2D` |
| JSON | Library `UJsonTool` | Validation, formatting, dot paths, array indices, key traversal, and array operations |
| CSV | Library `UCSVTool` | RFC 4180-compatible parsing, serialization, reading, writing, and row appending |
| Files and media | Library `UFileTool` | File/folder dialogs, file management, image loading, `Texture2D` / `RenderTarget` export |
| Audio | Runtime nodes | Load external WAV files as `SoundWave` objects |
| QR codes | Runtime nodes | Generate `Texture2D` QR codes entirely at runtime in C++ |
| Window control | Library `UWindowTool` | Position, size, title, always-on-top, minimize/maximize/restore, multi-monitor support |
| Configuration | Library `UConfigLibrary` | Read and write String / Int / Float / Bool INI values |
| System utilities | Library `USystemTool` | Clipboard, processes, single-instance locks, hashes, encoding, URLs, and local IP |
| Serial communication | Actor `ASerialPort` | Win64 serial-port communication exposed to Blueprint |

This README focuses on the product overview, key features, and common use cases. For complete node references, parameters, examples, and troubleshooting, see the detailed [English manual](HELP.en.md) or [Chinese manual](HELP.zh-CN.md).

## Requirements

- Unreal Engine `5.0.3` to `5.9+` (validated during development with UE 5.1.1)
- Windows `Win64`
- Visual Studio 2022 with the **Game development with C++** workload when building from source

## Installation

1. Copy `Plugins/SuperTool` into your project's `Plugins/SuperTool` directory.
2. Enable **Super Tool** from **Edit → Plugins** in the Unreal Editor.
3. Restart the editor if prompted. Search for `SuperTool` in the Blueprint context menu to find the available nodes.

Network actors such as `UDP`, `TCPClient`, and `WebSocketClient` can be placed in a level or spawned at runtime.

To build the development project in this repository, generate Visual Studio project files, build the `SuperToolDev` target for `Development Editor / Win64`, and then open `SuperToolDev.uproject`.

## Documentation and support

- [English documentation](HELP.en.md)
- [Chinese documentation](HELP.zh-CN.md)
- [FAB Marketplace](https://fab.com/s/8cc2582d9a39)
- [Demo files](https://drive.google.com/drive/folders/12L-YYYwZrZU2NG2W451nDYHZtAm-7TgJ?usp=drive_link)
- [Website](https://vinofx.com)
- [Issues](https://github.com/vino3dx/super-tool/issues)

## License and commercial use

Commercial licensing and usage terms for the Super Tool plugin are governed by the [FAB product page](https://fab.com/s/8cc2582d9a39). Please review the applicable terms before distributing the plugin or products that include it.

---

<a id="中文"></a>

# Super Tool（中文）

[English](#english) · [中文](#中文)

**面向 Unreal Engine 的蓝图运行时工具插件。**

[👉 **前往 FAB Marketplace 获取 Super Tool**](https://fab.com/s/8cc2582d9a39)

Super Tool 是一个由 C++ 驱动的 Unreal Engine 工具插件，将网络通信、数据解析、外部文件与媒体加载、窗口控制和桌面系统能力封装为易用的蓝图节点。它适合快速制作展览互动、数字标牌、桌面工具、数据可视化、网络控制程序和原型应用，减少重复编写底层 C++ 的工作。

## 核心特性

- UDP、TCP、WebSocket 和 HTTP/HTTPS 通信
- JSON、CSV 数据解析与文件读写
- 外部图片、WAV 音频和运行时 QR Code 加载/生成
- 窗口位置、尺寸、多显示器与置顶控制
- INI 配置、剪贴板、进程、命令行、环境变量与编码工具
- Win64 串口通信和文件目录监听
- 适用于 Unreal Engine 5.0.3 至 5.9+

## 详细文档

README 只负责介绍产品特性和典型使用场景；节点参数、安装步骤、示例和故障排查请查看详细手册：

- [English Manual](HELP.en.md)
- [中文使用手册](HELP.zh-CN.md)

## 相关链接

- [FAB Marketplace](https://fab.com/s/8cc2582d9a39)
- [演示文件](https://drive.google.com/drive/folders/12L-YYYwZrZU2NG2W451nDYHZtAm-7TgJ?usp=drive_link)
- [官网](https://vinofx.com)
- [问题反馈](https://github.com/vino3dx/super-tool/issues)

## 授权

Super Tool 插件的商业授权和使用条款以 [FAB 商品页](https://fab.com/s/8cc2582d9a39) 为准。发布包含本插件的产品前，请先阅读适用条款。
