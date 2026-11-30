<div align="center">

# Super Tool

**Blueprint-ready runtime utilities for Unreal Engine.**

[![Version](https://img.shields.io/badge/Version-4.6.0-2563eb?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)
[![Engine](https://img.shields.io/badge/Unreal%20Engine-5.0.3%20--%205.9%2B-334155?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)
[![Platform](https://img.shields.io/badge/Platform-Win64-0ea5e9?style=for-the-badge)](Plugins/SuperTool/SuperTool.uplugin)

[👉 **Get Super Tool on FAB Marketplace**](https://fab.com/s/8cc2582d9a39)

[English](README.md) · [简体中文](README.zh-CN.md)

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
