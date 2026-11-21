# Super Tool

**Blueprint-ready runtime utilities for Unreal Engine.**

[![Version](https://img.shields.io/badge/version-4.5.1-blue)](Plugins/SuperTool/SuperTool.uplugin)
[![Engine](https://img.shields.io/badge/engine-UE%205.1-lightgrey)](SuperToolDev.uproject)
[![Platform](https://img.shields.io/badge/platform-Win64-informational)](Plugins/SuperTool/SuperTool.uplugin)

**Language:** English · [简体中文](README.zh-CN.md) · [Home](README.md)

![Super Tool](Marketing/Hero/super-tool-readme-preview-1200x675.png)

---

## 1. Overview

Super Tool is a utility plugin for Unreal Engine developers. It turns four common runtime tasks into Blueprint nodes: UDP communication, external file loading, window control, and INI configuration. Everything is written in C++ and exposed through Blueprint Function Libraries (`UBlueprintFunctionLibrary`) plus one Blueprint-placeable Actor, so you can use it without writing any C++.

This repository ships two things:

- `Plugins/SuperTool` — the plugin itself, ready to drop into any UE 5.1 project;
- `SuperToolDev.uproject` — a development project used to build the plugin, run test levels, and demo the Blueprint setup.

---

## 2. Features

| Module | Blueprint entry point | Description |
|---|---|---|
| **UDP Communication** | Actor `UDP` | Open a UDP receiver, send datagrams (including broadcast and event mode); UTF-8 / ANSI / ASCII / HEX formats |
| **TCP Communication** | Actor `TCPClient` | Non-blocking TCP client with async DNS, Raw / NewLine framing, send queue, and Blueprint events |
| **WebSocket Communication** | Actor `WebSocketClient` | Built on the engine `WebSockets` module for connect/disconnect, UTF-8 text messaging, and Blueprint events |
| **HTTP Client** | Async nodes `Send HTTP Request` / `Download File HTTP` | Send async HTTP/HTTPS requests (`GET`/`POST`/`PUT`/`DELETE`/`PATCH`/`HEAD`) and download files with progress from any Blueprint |
| **JSON Utility** | Library `JsonTool` | Validate/format JSON and read/write/remove fields via dot paths and array indices (e.g. `items[0].title`) |
| **External File Loading** | Library `FileTool` | Load/export PNG/JPG textures, read/write TXT, check existence, list sorted files, and batch-load paired image/text data |
| **Window Control** | Library `WindowTool` | Control window position, size, title, always-on-top, minimize/maximize/restore, and multi-monitor placement |
| **INI Configuration** | Library `ConfigLibrary` | Read/write String/Int/Float/Bool INI values, check/remove keys; supports both relative and absolute paths |
| **System Utility** | Library `SystemTool` | Clipboard, external process launch, open URL/folder, command-line arguments, env vars, Unix timestamps, machine name, and Base64 |

### 2.1 UDP Communication

`UDP` is a placeable Actor. Nodes live under the `SuperTool|UDP` category.

| Node | Description |
|---|---|
| `Start UDP Receiver` | Binds a port and starts listening. Inputs: `Socket Name`, `Listen Port`. Calling it again closes the previous socket first |
| `Stop UDP Receiver` | Closes and destroys the receive socket. Also called automatically on `EndPlay` |
| `Receive UDP` | Reads **one** datagram and converts it to a string. Input: `Data Format`; output: `Out String`. Returns `false` when no datagram is available |
| `Send UDP` | Sends a string. Inputs: `Message`, `Target IP`, `Target Port`, `Data Format` |
| `Is Listening` | Read-only flag indicating whether the receiver is currently listening |

> **Important: receiving is poll-based.** The receive socket is non-blocking. `Receive UDP` attempts to read a single datagram per call — it returns `true` when data was read, and `false` immediately when the buffer is empty. Call it continuously from `Event Tick` or `Set Timer by Event`, and loop within a single tick until it returns `false`, otherwise datagrams will queue up in the socket buffer.

Supported formats: `UTF-8`, `ANSI`, `ASCII`, `HEX` (hex string, e.g. `01 0A FF`; input is parsed as space-separated two-digit hex bytes).

### 2.2 External File Loading

Library `FileTool`. Nodes live under `SuperTool|File`. All paths except `Load Texture From File` are resolved against `FPaths::ProjectDir()` — the folder containing the `.uproject` in the editor, and typically the executable folder in a packaged build. `Load Texture From File` takes an **absolute** path.

| Node | Description |
|---|---|
| `Read Text` | Reads a single TXT file. Returns an empty string if the file does not exist |
| `Load All External Texts` | Recursively reads every `*.txt` in a folder and returns the contents as an array |
| `Load Texture From File` | Loads an image from an **absolute** path into a `Texture2D` |
| `Load Single External Image As Texture` | Loads one image from a project-relative path into a `Texture2D` |
| `Load All External Images` | Recursively loads every `*.png` / `*.jpg` / `*.jpeg` in a folder into a `Texture2D` array |
| `Load All External Images And Texts` | Pairs images with TXT files by **base filename** and returns an array of `FDataStructure` |

`FDataStructure` fields: `Title` (base filename), `Content` (TXT contents), `Image` (matching `Texture2D`).

> Note: the batch nodes return arrays that are **not sorted by filename** — keys are merged through a `TSet`. Sort them in Blueprint if you need a stable order.

### 2.3 Window Control

Library `WindowTool`. Nodes live under `SuperTool|Window`.

| Node | Description |
|---|---|
| `Set Window Position` | Moves the window to a top-left position (`Pos X`, `Pos Y`) |
| `Set Window Size` | Resizes the window (`Width`, `Height`) |
| `Get Window Position` | Returns the window's top-left position as `FVector2D` |
| `Get Window Size` | Returns the window size as `FVector2D` |

Implemented against the engine's main `SWindow`. It is meant for windowed deployments such as multi-display walls, unusual display shapes, and kiosks. The window cannot be moved while running exclusive fullscreen.

### 2.4 INI Configuration

Library `ConfigLibrary`. Nodes live under `SuperTool|Config`.

| Node | Description |
|---|---|
| `Read Config` | Inputs: `File Name`, `Section`, `Key`, `Default Value`. Returns `Default Value` when the file or key is missing |
| `Write Config` | Inputs: `File Name`, `Section`, `Key`, `Value`. Creates the file if it does not exist, then writes to disk |

Path rules: `FPaths::ProjectDir()` in the editor, `FPaths::LaunchDir()` (executable folder) in a packaged build; absolute paths are also supported. Additional nodes include `Write Config (Checked)`, typed `Read/Write Config Int/Float/Bool`, `Has Config Key`, and `Remove Config Key`.

### 2.5 HTTP Client

Async Blueprint nodes under `SuperTool|HTTP` (usable in any Blueprint without placing an Actor):

| Node | Description |
|---|---|
| `Send HTTP Request` | Async HTTP/HTTPS request (`GET`/`POST`/`PUT`/`DELETE`/`PATCH`/`HEAD`, custom headers, body, timeout) with `OnSuccess` and `OnFailed` pins |
| `Download File HTTP` | Async file download to local disk (auto-creates parent directories) with `OnProgress`, `OnSuccess`, and `OnFailed` pins |

### 2.6 JSON Utility

Library `JsonTool` under `SuperTool|JSON`, supporting dot paths and array indices (e.g. `user.profile.name`, `items[0].title`):

| Node | Description |
|---|---|
| `Is Valid JSON` / `Format JSON` | Validate JSON syntax; pretty-print or compact |
| `Has JSON Field` | Check if a path exists |
| `Get JSON String` / `Int` / `Float` / `Bool` / `Array` | Read typed values by path (objects/arrays serialize to compact JSON; empty path reads root arrays) |
| `Set JSON String` / `Int` / `Float` / `Bool` | Set or insert fields by path (empty input starts from `{}`, intermediate objects auto-created) |
| `Remove JSON Field` / `Make JSON From Map` | Remove a field by path or build a JSON object from `Map<String, String>` |

### 2.7 System Utility

Library `SystemTool` under `SuperTool|System`:

| Node | Description |
|---|---|
| `Copy Text To Clipboard` / `Paste Text From Clipboard` | Read and write system clipboard text |
| `Launch External Process` | Launch an external executable asynchronously with arguments and optional hidden window |
| `Open URL In Browser` / `Open Folder In Explorer` | Open `http://`/`https://` URLs in the default browser or open folders in OS explorer |
| `Get Command Line Argument` / `Has Command Line Flag` | Read `-Key=Value` arguments and `-Flag` switches from the process command line |
| `Get Environment Variable` | Read OS environment variables |
| `Get Unix Timestamp (Seconds)` / `(Milliseconds)` / `Get Formatted Local Time` | Get UTC Unix timestamps and formatted local date/time |
| `Get Machine Name` / `Get Project Or Launch Directory` | Get local host name and unified runtime base directory |
| `Base64 Encode` / `Base64 Decode` | Encode/decode UTF-8 text and Base64 |

---

## 3. Screenshots

![Super Tool overview](Marketing/Hero/super-tool-hero-1600x900.png)

<p align="center">
  <img src="Marketing/Thumbnail/super-tool-thumbnail-1440x1080.png" width="720" alt="Super Tool product shot">
</p>

---

## 4. Supported Engine and Platforms

| Item | Value |
|---|---|
| Engine version | **Unreal Engine 5.1** (`EngineAssociation` is `5.1` in `SuperToolDev.uproject`) |
| Platforms | **Win64** only — the module's `PlatformAllowList` in `SuperTool.uplugin` lists `Win64` |
| Plugin version | **4.5.1** (from `Plugins/SuperTool/SuperTool.uplugin`) |
| Module type | Runtime |

The plugin targets UE 5.1 and uses the 5.1-era API. It has **not** been validated on UE 5.2 / 5.3 / 5.4 / 5.5 — build and test it yourself before relying on it there.

---

## 5. Installation

The plugin is distributed as **source code**. No precompiled binaries are provided.

### 5.1 As a plugin for another project

1. Copy the whole `Plugins/SuperTool` folder into your project's `Plugins/` directory (create it if needed).
2. Enable the plugin in your `.uproject`:

   ```json
   "Plugins": [
       { "Name": "SuperTool", "Enabled": true }
   ]
   ```

3. Regenerate project files and build — or launch the editor and accept the prompt to compile the missing modules.
4. Once built, the nodes appear under the `SuperTool` category in Blueprint.

### 5.2 Using the development project in this repository

`Binaries`, `Intermediate`, and other build outputs are excluded from the repository, so **double-clicking `SuperToolDev.uproject` right after cloning will report missing modules**. Build it first:

1. Right-click `SuperToolDev.uproject` → **Generate Visual Studio project files**.
2. Open the generated `SuperToolDev.sln`, select **Development Editor** / **Win64**, and build the `SuperToolDev` target.
3. Double-click `SuperToolDev.uproject` to open the editor, or press `F5` in Visual Studio to debug.

---

## 6. Repository layout

```text
super-tool/
├── Config/                     # Engine and input settings for the dev project
├── Content/                    # Dev project assets (test levels, demo Blueprint)
│   ├── Blueprints/
│   │   └── BP_SuperTool_UDP.uasset
│   └── Levels/
│       ├── Map_Default.umap
│       └── Map_SuperToolTest.umap
├── Marketing/                  # Product marketing media (not plugin runtime assets)
│   ├── Icon/                   # Product icon
│   ├── Hero/                   # Key visual and README preview
│   ├── Thumbnail/              # Product shot and store thumbnail
│   ├── Screenshots/            # Real editor/Blueprint screenshots (to be added)
│   └── Source/                 # Original artwork (uncompressed, uncropped)
├── Plugins/
│   └── SuperTool/              # ★ The plugin
│       ├── Config/
│       ├── Resources/          # Plugin icon (Icon128.png)
│       ├── Source/SuperTool/   # C++ sources
│       └── SuperTool.uplugin
├── Source/
│   └── SuperToolDev/           # Primary game module of the dev project
├── .editorconfig
├── .gitignore
├── .vsconfig
├── README.md                   # Entry point (bilingual)
├── README.zh-CN.md             # Full Chinese documentation
├── README.en.md                # Full English documentation
├── SuperToolDev.png            # Dev project thumbnail
└── SuperToolDev.uproject       # Dev project
```

---

## 7. About the example project

`SuperToolDev` is the development and validation project for the plugin. It is **not** part of the product:

- `Content/Levels/Map_Default.umap` — default startup level;
- `Content/Levels/Map_SuperToolTest.umap` — functional test level, containing an instance of `BP_SuperTool_UDP`;
- `Content/Blueprints/BP_SuperTool_UDP.uasset` — Blueprint subclass of the `UDP` Actor, useful as a send/receive demo.

---

## 8. Version history

| Version | Notes |
|---|---|
| 4.5.1 | Current. Includes the UDP, external file loading, window control, and INI configuration modules |

Earlier release notes were not migrated when this repository was split out.

---

## 9. FAQ

**Q: Double-clicking `SuperToolDev.uproject` says the module is missing or could not be loaded.**
A: The repository does not contain build outputs. Generate project files and build first — see 5.2.

**Q: `Receive UDP` always returns `false`.**
A: That is by design. Receiving is a non-blocking poll: it returns `false` immediately when nothing is buffered. Call it repeatedly from Tick or a timer, and loop within one tick until it returns `false`. Also verify that `Start UDP Receiver` bound the port successfully, that the sender's IP and port are correct, and that no firewall is blocking the traffic.

**Q: A packaged build cannot find my external files.**
A: Relative paths in `FileTool` resolve against `FPaths::ProjectDir()`, which in a packaged build is normally the executable folder. Deploy the files alongside the executable, or use the absolute-path node.

**Q: Where does `Write Config` put the INI file in a packaged build?**
A: `ConfigLibrary` uses `FPaths::LaunchDir()` outside the editor — that is the executable folder.

**Q: How do I apply C++ changes?**
A: For `.cpp`-only edits, Live Coding (`Ctrl + Alt + F11`) works with the editor open. Editing headers (adding or changing `UFUNCTION` / `UPROPERTY`) changes reflection data, so close the editor, rebuild, and relaunch.

**Q: Are Linux, macOS, or consoles supported?**
A: The module allow list contains only `Win64`. Other platforms are neither declared nor tested.

---

## 10. License and commercial use

- This repository does **not** include a `LICENSE` file, and no repository-level license is declared on GitHub.
- Two files — `Plugins/SuperTool/Source/SuperTool/Private/SuperTool.cpp` and `Public/SuperTool.h` — carry an **MIT license notice** in their headers (Copyright © 2025 Vino). The remaining source files carry no individual license notice.
- Commercial distribution and licensing of the plugin are governed by its **FAB product page**: https://fab.com/s/8cc2582d9a39

Check the FAB listing for the terms that apply to commercial integration.

---

## 11. Links

- **FAB listing**: https://fab.com/s/8cc2582d9a39
- **Documentation**: https://exclusive-hugger-d24.notion.site/Plugin-Super-Tool-1c3e83383f2380e0a803dc73cbeed6b5
- **Issues**: https://github.com/vino3dx/super-tool/issues
- **Author**: https://vinofx.com
- **GitHub**: https://github.com/vinceofx
