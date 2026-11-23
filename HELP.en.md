# Super Tool Documentation (English)

> **Language:** [简体中文](HELP.zh-CN.md) · **English** · [Back to README](README.md)

[![Version](https://img.shields.io/badge/Version-4.5.2-2563eb)](Plugins/SuperTool/SuperTool.uplugin)
[![Engine](https://img.shields.io/badge/Unreal%20Engine-5.0.3%20--%205.9%2B-334155)](Plugins/SuperTool/SuperTool.uplugin)
[![Platform](https://img.shields.io/badge/Platform-Win64-0ea5e9)](Plugins/SuperTool/SuperTool.uplugin)

---

## Table of Contents

1. [Overview & Ideal Use Cases](#1-overview--ideal-use-cases)
2. [Requirements & Installation](#2-requirements--installation)
3. [Networking Modules](#3-networking-modules)
   - [3.1 UDP Communication (AUDP)](#31-udp-communication-audp)
   - [3.2 TCP Client (ATCPClient)](#32-tcp-client-atcpclient)
   - [3.3 WebSocket Client (AWebSocketClient)](#33-websocket-client-awebsocketclient)
   - [3.4 HTTP Client (Async Blueprint Nodes)](#34-http-client-async-blueprint-nodes)
4. [Data Parsing Modules](#4-data-parsing-modules)
   - [4.1 JSON Utility (UJsonTool)](#41-json-utility-ujsontool)
   - [4.2 CSV Utility (UCSVTool)](#42-csv-utility-ucsvtool)
5. [Files & Media](#5-files--media)
   - [5.1 External File & Image Tools (UFileTool)](#51-external-file--image-tools-ufiletool)
6. [Configuration, Window & System Modules](#6-configuration-window--system-modules)
   - [6.1 INI Configuration (UConfigLibrary)](#61-ini-configuration-uconfiglibrary)
   - [6.2 Window & Multi-Monitor Control (UWindowTool)](#62-window--multi-monitor-control-uwindowtool)
   - [6.3 System & Process Utilities (USystemTool)](#63-system--process-utilities-usystemtool)
7. [Example Use Cases](#7-example-use-cases)
8. [Packaging & Runtime Notes](#8-packaging--runtime-notes)
9. [Support & Contact](#9-support--contact)

---

## 1. Overview & Ideal Use Cases

**Super Tool** is a lightweight runtime utility plugin for Unreal Engine built specifically for Blueprint-first workflows. All underlying logic is implemented in clean, reliable C++ and exposed as intuitive Blueprint nodes and placeable Actors—so you can ship faster without rewriting boilerplate C++.

**Perfect for:**

- Real-time visualization, digital twins, interactive exhibitions, and multi-display walls
- External hardware & show-control integration (UDP / TCP / WebSocket)
- Data-driven applications and REST API integration (HTTP / JSON / CSV)
- Dynamic runtime loading of external images and text (no repackaging required)
- Configurable desktop applications, tools, and rapid indie prototypes

---

## 2. Requirements & Installation

### Requirements

- **Unreal Engine**: `5.0.3` – `5.9+` (primary development & testing target: UE 5.1.1)
- **Platform**: `Win64`
- **Compiler** (source build only): Visual Studio 2022 with the *Game development with C++* workload

### Installation

1. Copy the plugin folder into your project:
   ```text
   YourProject/Plugins/SuperTool
   ```
2. Open Unreal Editor.
3. Navigate to **Edit → Plugins** and search for **`SuperTool`**.
4. Enable the plugin and restart Unreal Editor when prompted.
5. Right-click in any Blueprint graph and search for **`SuperTool`** to browse all categories.

### Demo Files

- [Download demo files (Google Drive)](https://drive.google.com/drive/folders/12L-YYYwZrZU2NG2W451nDYHZtAm-7TgJ?usp=drive_link)

---

## 3. Networking Modules

All three socket/connection modules (`UDP`, `TCPClient`, `WebSocketClient`) are implemented as **Actors**. Place them in your level or spawn them at runtime—they automatically disconnect and release sockets on `EndPlay` / destruction, **with Actor Tick disabled and no extra worker threads**.

> **Standard Blueprint pattern**: Create a Blueprint subclass of `UDP` / `TCPClient` / `WebSocketClient` → place it in your level → in `BeginPlay`, **Assign (bind) events first** → then call Start / Connect.

---

### 3.1 UDP Communication (`AUDP`)

- **Blueprint Class**: Actor `UDP`
- **Category**: `SuperTool|UDP`
- **Data Formats** (`EUDPDataFormat`): `UTF-8 String`, `ANSI String`, `ASCII String`, `Hex String` (e.g. `"01 0A FF"` or `"010AFF"`)

#### Functions

| Node | Type | Description |
|---|---|---|
| `Start UDP Receiver` | Callable | Bind a local port in **polling mode** (`ListenPort = 0` lets the OS pick an available port). Calling it again closes any existing socket first |
| `Start UDP Receiver With Events` | Callable | Bind a local port in **event mode**; the actor polls internally and fires `On UDP Data Received` (recommended) |
| `Stop UDP Receiver` | Callable | Stop listening, cancel event polling, and release the receive socket (called automatically on `EndPlay`) |
| `Receive UDP` | Callable | Poll one datagram and decode it into a string; returns `false` if no datagram is waiting |
| `Receive UDP Ex` | Callable | Poll one datagram with explicit status (`Data` / `No Data` / `Error`) plus `SenderIP` and `SenderPort` |
| `Send UDP` | Callable | Send a datagram to `TargetIP` (broadcast addresses supported) and `TargetPort` (1–65535) |
| `Get Local UDP Port` | Pure | Return the actual bound local port, or `0` when not listening |
| `Get Last UDP Error` | Pure | Return the last error message; automatically cleared after a successful operation |

#### Properties & Events

| Name | Kind | Description |
|---|---|---|
| `bIsListening` | Read-Only | Whether the receive socket is bound and listening |
| `bIsEventMode` | Read-Only | Whether event-driven receive mode is active |
| `On UDP Data Received` | Event | Fired in event mode with `Message`, `SenderIP`, `SenderPort` |
| `On UDP Error` | Event | Fired on UDP errors with `ErrorMessage` |

> **Tip**: Prefer **`Start UDP Receiver With Events`** for everyday Blueprint use. If you use polling mode (`Start UDP Receiver`), loop `Receive UDP` / `Receive UDP Ex` until no data remains so incoming datagrams do not accumulate.

---

### 3.2 TCP Client (`ATCPClient`)

- **Blueprint Class**: Actor `TCPClient`
- **Category**: `SuperTool|TCP`
- **Framing Modes** (`ETCPMessageFraming`):
  - `None (Raw Stream)`: Delivers bytes as they arrive
  - `New Line (LF)`: Fires one event per `\n`-terminated line (trailing `\r` stripped automatically)

#### Functions

| Node | Type | Description |
|---|---|---|
| `Connect TCP` | Callable | Start a non-blocking connection (supports IPv4 and async DNS) with `DataFormat`, `Framing`, and `ConnectTimeout` |
| `Disconnect TCP` | Callable | Close the connection cleanly (does not fire `On TCP Disconnected`, preventing recursive callbacks) |
| `Send TCP` | Callable | Send formatted payload with optional `bAppendNewLine`; unsent bytes are queued and flushed automatically (8 MB cap) |
| `Is TCP Connected` | Pure | Return whether the connection is established |
| `Get Last TCP Error` | Pure | Return the last error message; cleared after a successful operation |

#### Properties & Events

| Name | Kind | Description |
|---|---|---|
| `bIsConnected` / `bIsConnecting` | Read-Only | Current connection state |
| `On TCP Connected` | Event | Fired when the TCP handshake completes |
| `On TCP Data Received` | Event | Fired when data arrives (`Message`) |
| `On TCP Disconnected` | Event | Fired when closed by the server or network (`Reason`); safe to reconnect inside this event |
| `On TCP Error` | Event | Fired on connection failure, timeout, or socket error (`ErrorMessage`) |

---

### 3.3 WebSocket Client (`AWebSocketClient`)

- **Blueprint Class**: Actor `WebSocketClient`
- **Category**: `SuperTool|WebSocket`

#### Functions

| Node | Type | Description |
|---|---|---|
| `Connect WebSocket` | Callable | Connect to a `ws://` or `wss://` endpoint; closes any existing connection first |
| `Connect WebSocket With Headers` | Callable | Connect with custom upgrade headers (e.g. `Authorization`) and optional sub-protocol `Protocol` |
| `Disconnect WebSocket` | Callable | Close the connection (does not fire `On WebSocket Closed` and cancels any scheduled auto-reconnect) |
| `Send WebSocket Text` | Callable | Send a UTF-8 text frame |
| `Send WebSocket Bytes` | Callable | Send a raw byte array (`TArray<uint8>`) as a binary frame |
| `Send WebSocket Hex` | Callable | Parse a HEX string (e.g. `"01 0A FF"`) and send it as a binary frame |
| `Set WebSocket Auto Reconnect` | Callable | Configure automatic reconnect on unexpected disconnects/errors (`MaxRetryAttempts = 0` retries indefinitely) |
| `Is WebSocket Connected` | Pure | Return whether the connection is established |
| `Get WebSocket URL` | Pure | Return the current or last connection URL |
| `Get Last WebSocket Error` | Pure | Return the last error message |

#### Events

| Name | Description |
|---|---|
| `On WebSocket Connected` | Fired when the WebSocket connection is established |
| `On WebSocket Message` | Fired when a text message arrives (`Message`) |
| `On WebSocket Closed` | Fired when closed by the server or network (`StatusCode`, `Reason`, `bWasClean`) |
| `On WebSocket Error` | Fired on connection or transport errors (`ErrorMessage`) |
| `On WebSocket Reconnecting` | Fired right before an automatic reconnect attempt starts (`AttemptNumber`) |

---

### 3.4 HTTP Client (Async Blueprint Nodes)

- **Blueprint Entry**: Search and call directly in any Blueprint (Actor, Widget, Level Blueprint)—**no Actor required**
- **Category**: `SuperTool|HTTP`

| Node | Key Inputs | Execution Pins | Description |
|---|---|---|---|
| `Send HTTP Request` | `URL`, `Headers`, `Method` (GET/POST/PUT/DELETE/PATCH/HEAD), `Body`, `ContentType`, `TimeoutSeconds` | `OnSuccess` (StatusCode, ResponseBody, ResponseHeaders)<br>`OnFailed` (StatusCode, ErrorMessage, ResponseBody) | Sends an async HTTP/HTTPS request; 2xx triggers `OnSuccess`, otherwise `OnFailed` |
| `Download File HTTP` | `URL`, `SaveFilePath`, `Headers`, `TimeoutSeconds` | `OnProgress` (BytesReceived, ContentLength, Progress)<br>`OnSuccess` (SavedFilePath, FileSize)<br>`OnFailed` (StatusCode, ErrorMessage) | Downloads a remote file to disk asynchronously (auto-creates parent directories) |
| `Download Image As Texture` | `URL`, `Headers`, `TimeoutSeconds` | `OnSuccess` (Texture, Width, Height)<br>`OnFailed` (StatusCode, ErrorMessage) | Downloads an image (PNG/JPG/BMP/TGA) and decodes it into a `Texture2D` off the game thread |

---

## 4. Data Parsing Modules

### 4.1 JSON Utility (`UJsonTool`)

- **Category**: `SuperTool|JSON`
- **Path Syntax**: Supports dot paths and array indices, such as `user.profile.name` or `items[0].title`.

| Node | Description |
|---|---|
| `Is Valid JSON` | Validate whether a string is a valid JSON object or array |
| `Format JSON` | Pretty-print with indentation or compact to a single line |
| `Has JSON Field` | Check whether a field exists at `FieldPath` |
| `Get JSON String` / `Int` / `Float` / `Bool` | Read typed values by path (nested objects/arrays serialize to compact JSON when read as String) |
| `Get JSON Array` | Read an array at `FieldPath` as `TArray<FString>` (leave path empty for root-level arrays) |
| `Get JSON Object Keys` | List all keys of a JSON object at `FieldPath` (empty path for root object) |
| `Get JSON Array Length` | Return the element count of a JSON array at `FieldPath` (empty path for root array) |
| `Set JSON String` / `Int` / `Float` / `Bool` | Set or insert typed fields (auto-creates intermediate objects; empty input starts from `{}`) |
| `Append JSON Array String` | Append a string element to a JSON array at `FieldPath` (auto-creates array/objects if missing) |
| `Remove JSON Field` | Remove a field at `FieldPath` |
| `Make JSON From Map` | Build a JSON object string from `TMap<FString, FString>` |

---

### 4.2 CSV Utility (`UCSVTool`)

- **Category**: `SuperTool|CSV`
- **Struct**: `FSuperToolCSVRow` (`TArray<FString> Columns`)
- Fully **RFC 4180** compliant (quoted fields, escaped `""`, commas and newlines inside cells).

| Node | Description |
|---|---|
| `Parse CSV String` | Parse CSV text into `TArray<FSuperToolCSVRow>` |
| `Build CSV String` | Serialize rows into standard RFC 4180 CSV text |
| `Read CSV File` | Read and parse an external CSV file (relative or absolute path) |
| `Write CSV File` | Write rows to a UTF-8 CSV file (auto-creates parent directories, overwrites existing file) |
| `Append CSV Row` | Append a single row to a CSV file (creates file if missing; ideal for logging/telemetry) |

---

## 5. Files & Media

### 5.1 External File & Image Tools (`UFileTool`)

- **Category**: `SuperTool|File`
- **Paired Struct**: `FDataStructure` (`Title`, `Content`, `Image`)
- **Path Rules**: Supports both absolute paths and project-relative paths (`FPaths::ProjectDir()`).

#### Text & Binary I/O

| Node | Description |
|---|---|
| `Read Text` | Read a TXT file into a string (returns empty string if missing) |
| `Write Text` | Write UTF-8 text to disk (auto-creates parent directories; supports overwrite or append) |
| `Read File Bytes` / `Write File Bytes` | Read or write raw binary byte arrays (`TArray<uint8>`) |

#### Image Loading & Exporting

| Node | Description |
|---|---|
| `Load Texture From File` | Synchronously load an image from disk into a `Texture2D` |
| `Load Texture From File Async` | **Async node**: Reads & decodes PNG/JPG/BMP/TGA on a background thread without hitching the game thread |
| `Load Single External Image As Texture` | Load a single external image into a `Texture2D` |
| `Load All External Images` | Recursively load all PNG/JPG/JPEG images in a folder |
| `Load All External Texts` | Recursively read all TXT files in a folder |
| `Load All External Images And Texts` | Pair images with matching TXT files by base filename into `TArray<FDataStructure>` (great for galleries, kiosks, visual novels) |
| `Save Texture To PNG` | Export an uncompressed `BGRA8` `Texture2D` to a PNG file |
| `Save RenderTarget To Image` | Export a `TextureRenderTarget2D` to PNG or JPEG (auto-detected by extension, with `bForceOpaqueAlpha` and JPEG `Quality`) |

#### Native OS Dialogs (Editor & Packaged Win64)

| Node | Description |
|---|---|
| `Open File Dialog` | Open the native Windows file picker (supports multi-select and filters like `Images (*.png;*.jpg)\|*.png;*.jpg\|All Files\|*.*`) |
| `Save File Dialog` | Open the native Windows save-file dialog |
| `Open Folder Dialog` | Open the native Windows folder picker |

#### File & Directory Management

| Node | Description |
|---|---|
| `Does File Exist` / `Does Directory Exist` | Check if a file or directory exists |
| `List Files In Folder` | List files matching a wildcard filter (e.g. `*.png`), sorted alphabetically, with optional recursion |
| `Copy File` / `Move File` / `Delete File` | Copy, move/rename, or delete files (auto-creates destination directories) |
| `Create Directory` / `Delete Directory` | Create directories recursively or remove a directory |
| `Get File Size` / `Get File Modified Time` | Return file size in bytes (`-1` if missing) or last modified UTC timestamp |

---

## 6. Configuration, Window & System Modules

### 6.1 INI Configuration (`UConfigLibrary`)

- **Category**: `SuperTool|Config`
- **Path Rules**: Relative paths resolve to `ProjectDir` in Editor and `LaunchDir` (next to the `.exe`) in packaged builds; absolute paths are also supported.

| Node | Description |
|---|---|
| `Read Config` / `Write Config` | Read/write string values (default file: `Config.ini`) with fallback default value |
| `Write Config (Checked)` | Write string value and return `bool` indicating write success |
| `Read Config Int` / `Float` / `Bool` | Read typed INI values (`Bool` accepts `true/false`, `1/0`, `yes/no`) |
| `Write Config Int` / `Float` / `Bool` | Write typed INI values and return success status |
| `Has Config Key` / `Remove Config Key` | Check whether a key exists or delete a key from a section |

---

### 6.2 Window & Multi-Monitor Control (`UWindowTool`)

- **Category**: `SuperTool|Window`
- **Monitor Struct**: `FSuperToolMonitorInfo` (`Name`, `NativeWidth`, `NativeHeight`, `WorkAreaPosition`, `WorkAreaSize`, `bIsPrimary`)

| Node | Description |
|---|---|
| `Get Window Position` / `Set Window Position` | Read or move the game window's top-left screen coordinates (`PosX`, `PosY`) |
| `Get Window Size` / `Set Window Size` | Read or resize the game window (`Width`, `Height`) |
| `Set Window Title` | Dynamically update the window title |
| `Set Window Always On Top` | Toggle always-on-top window behavior (Win64) |
| `Minimize Window` / `Maximize Window` / `Restore Window` | Minimize, maximize, or restore the game window |
| `Get Display Monitor Count` | Get the count of connected monitors |
| `Get Display Monitors` | Retrieve resolution, work-area bounds, and primary flag for every connected monitor |
| `Move Window To Monitor` | Move the window to a 0-based monitor index, optionally resizing it to match the monitor work area |

> **Note**: Moving and resizing the window requires **Windowed** or **Windowed Fullscreen** mode and has no effect in exclusive fullscreen.

---

### 6.3 System & Process Utilities (`USystemTool`)

- **Category**: `SuperTool|System`

#### Clipboard, Desktop & Launch Environment

| Node | Description |
|---|---|
| `Copy Text To Clipboard` / `Paste Text From Clipboard` | Read and write UTF-8 text via the system clipboard |
| `Open URL In Browser` | Open an `http://` or `https://` URL in the default browser |
| `Open Folder In Explorer` | Open a directory in Windows Explorer |
| `Get Command Line Argument` / `Has Command Line Flag` | Read `-Key=Value` arguments or check `-Flag` switches |
| `Get Environment Variable` | Read an OS environment variable by name |
| `Get Machine Name` / `Get Project Or Launch Directory` | Get local hostname or runtime base directory |
| `Get Local IP Addresses` | List active local IPv4 addresses (optionally including `127.0.0.1`) |

#### Process Management & Async Commands

| Node | Description |
|---|---|
| `Launch External Process` | Launch an executable without blocking the game thread and return its `ProcessId` |
| `Execute Command Async` | **Async node**: Run an external command/script (`cmd.exe`, `python`, `ffmpeg`, etc.) off-thread and capture `ExitCode`, `StdOut`, and `StdErr` |
| `Is Process Running` / `Kill Process` | Check whether a `ProcessId` is alive or terminate it (with optional child-tree termination) |
| `Is Another Instance Running` | Win64 single-instance guard using a named mutex (`UniqueAppName`); first launch returns `false` and holds the lock until exit |

#### Timestamps, Encoding & Hashing

| Node | Description |
|---|---|
| `Get Unix Timestamp (Seconds)` / `(Milliseconds)` | Get current UTC Unix timestamp |
| `Get Formatted Local Time` | Format local date/time (default `%Y-%m-%d %H:%M:%S`) |
| `Base64 Encode` / `Base64 Decode` | Convert between UTF-8 text and Base64 |
| `URL Encode` / `URL Decode` | Percent-encode/decode URL query strings |
| `Compute MD5` / `Compute File MD5` | Compute lowercase 32-char MD5 hash of a string or large disk file (chunk-streamed) |
| `Compute SHA256` / `Compute HMAC-SHA256` | Compute 64-char SHA-256 hash or HMAC-SHA256 signature for API authentication |

---

## 7. Example Use Cases

- **Persistent Window Layout (Multi-Display Kiosks)**
  - On exit: `Get Window Position` + `Get Window Size` → save via `Write Config Int` to `Layout.ini`
  - On startup: `Read Config Int` → `Set Window Position` + `Set Window Size` (or `Move Window To Monitor`)
- **External Hardware / Show Control**
  - Place `UDP` or `TCPClient` in the level → bind receive events in `BeginPlay` → listen/connect → drive animations or UI directly from incoming HEX or text commands
- **Dynamic Cloud-Driven UI**
  - `Send HTTP Request` → parse response with `Get JSON Array` / `Get JSON String` → load remote thumbnails asynchronously via `Download Image As Texture`
- **Zero-Repackage Content Updates**
  - Drop images and matching `.txt` files next to the executable → call `Load All External Images And Texts` to populate galleries or exhibit cards dynamically

---

## 8. Packaging & Runtime Notes

1. **WebSocket & HTTP Domain Restrictions in Packaged Builds (Important)**
   - In **Shipping / Test** builds, Unreal's `libwebsockets` and HTTP stack may enforce domain allow-lists. If external connections are blocked after packaging, configure `[HTTP]` in `Config/DefaultEngine.ini`:
     ```ini
     [HTTP]
     AllowedDomains=
     ```
     (Or pass `-DisableHttpDomainRestrictions` on the command line for local/kiosk troubleshooting.)
2. **Relative Paths in Packaged Builds**
   - `ConfigLibrary` resolves relative paths next to the packaged executable (`LaunchDir`). Ensure external assets/config files are placed in the expected directory, or build absolute paths using `Get Project Or Launch Directory`.
3. **Ports & Firewall**
   - Ensure UDP listen ports are free and allow access if Windows Defender Firewall prompts on first run.
4. **Window Mode**
   - Window positioning/resizing works in **Windowed** and **Windowed Fullscreen** modes; exclusive fullscreen locks the window.

---

## 9. Support & Contact

- **Website**: https://vinofx.com
- **Fab Marketplace**: https://fab.com/s/8cc2582d9a39
- **Email**: vino3dx@gmail.com
- **Issues**: https://github.com/vino3dx/super-tool/issues
- **Demo Files**: [Google Drive](https://drive.google.com/drive/folders/12L-YYYwZrZU2NG2W451nDYHZtAm-7TgJ?usp=drive_link)
