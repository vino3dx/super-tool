# Super Tool

**Blueprint-ready runtime utilities for Unreal Engine.**
为虚幻引擎打造的蓝图可用运行时工具集。

[![Version](https://img.shields.io/badge/version-4.5.1-blue)](Plugins/SuperTool/SuperTool.uplugin)
[![Engine](https://img.shields.io/badge/engine-UE%205.1-lightgrey)](SuperToolDev.uproject)
[![Platform](https://img.shields.io/badge/platform-Win64-informational)](Plugins/SuperTool/SuperTool.uplugin)

![Super Tool](Marketing/Hero/super-tool-readme-preview-1200x675.png)

---

**Language / 语言：** [简体中文](README.zh-CN.md) · [English](README.en.md)

---

## What is Super Tool

Super Tool is an Unreal Engine plugin that exposes a set of practical runtime features as Blueprint nodes: UDP communication, external file loading, window control, and INI configuration. Everything is implemented in C++ and exposed through Blueprint Function Libraries and a Blueprint-usable Actor.

Super Tool 是一款虚幻引擎插件，把 UDP 通信、外部文件加载、窗口控制、INI 配置这四类实用运行时能力封装成蓝图节点。全部由 C++ 实现，通过蓝图函数库和可直接使用的 Actor 暴露给蓝图。

| Feature / 功能 | Description / 说明 |
|---|---|
| **UDP Communication** | Send and receive UDP datagrams with UTF-8 / ANSI / ASCII / HEX encoding.<br>收发 UDP 数据报，支持 UTF-8 / ANSI / ASCII / HEX 编码。 |
| **External File Loading** | Load images (PNG / JPG / JPEG) as `Texture2D` and read text files at runtime, including batch loading with image/text pairing.<br>运行时把图片（PNG / JPG / JPEG）加载为 `Texture2D`、读取文本文件，并支持按文件名配对批量加载。 |
| **Window Control** | Read and set the game window position and size at runtime.<br>运行时读取与设置游戏窗口的位置和尺寸。 |
| **INI Configuration** | Read and write INI keys next to the project or the packaged executable.<br>读写项目目录或打包后可执行文件同级的 INI 配置。 |

> This repository contains **both** the plugin (`Plugins/SuperTool`) and a development project (`SuperToolDev.uproject`) used to build, test, and demo it.
> 本仓库**同时**包含插件本体（`Plugins/SuperTool`）与用于编译、测试和演示的开发工程（`SuperToolDev.uproject`）。

## Requirements

- Unreal Engine **5.1**
- **Win64** (the plugin module declares `Win64` as its only allowed platform)
- Visual Studio 2022 with the "Game development with C++" workload (source build only)

## Quick start

1. Copy `Plugins/SuperTool` into your project's `Plugins/` folder.
2. Enable **Super Tool** in your `.uproject`.
3. Rebuild your project and use the nodes under the `SuperTool` category in Blueprint.

Full instructions, Blueprint API details, and FAQ:

- [简体中文完整文档](README.zh-CN.md)
- [Full English documentation](README.en.md)

## Links

- **FAB**: https://fab.com/s/8cc2582d9a39
- **Documentation**: https://exclusive-hugger-d24.notion.site/Plugin-Super-Tool-1c3e83383f2380e0a803dc73cbeed6b5
- **Issues**: https://github.com/vino3dx/super-tool/issues
- **Author**: [vinofx.com](https://vinofx.com) · [github.com/vinceofx](https://github.com/vinceofx)

## License

This repository does not ship a `LICENSE` file. Some source files carry an MIT notice in their header; commercial licensing of the plugin is governed by its FAB product page. See the licensing section of the full documentation for details.

本仓库未附带 `LICENSE` 文件。部分源文件头部包含 MIT 声明，插件的商业授权以 FAB 商品页为准。详见完整文档的授权说明章节。
