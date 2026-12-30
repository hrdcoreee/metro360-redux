# metro360-redux

**English** | [Русский](README_RU.md)

A clean-room mod suite for the **stock Xbox 360 Metro Dashboard (`2.0.17559.0`)** targeting **RGH / JTAG / BadUpdate (Freeboot)** consoles — completely in memory, with **zero NAND/flash modifications**.

For a full list of implemented and planned capabilities, see **[FEATURES.md](FEATURES.md)**.

## Overview

`metro360-redux` preserves the native speed, look, and feel of the official Xbox 360 Metro UI while replacing dead Xbox Live tiles and ads with a customizable home layout, custom games/apps integration directly inside the stock library pages, console-wide accent color theming, and seamless editing tools both on the console and from a desktop PC.

## Repository Structure

- [`plugin/`](plugin/README.md) — System **DashLaunch plugin** (`metro360-redux.xex`) that installs in-memory PowerPC hooks when `dash.xex 2.0.17559.0` loads, injects custom games/apps and accent colors, and hosts an isolated `LayoutSync` server (`TCP/UDP 36088`).
- [`editor_app/`](editor_app/) — Native **60 FPS on-console editor** (`MetroLayoutEditor.xex`, D3D9 + XuiRender) for editing layouts, accent colors, and the Games/Apps library with a controller.
- [`studio/`](studio/) — Cross-platform desktop companion **Metro360 Studio** (C# + Avalonia 11 + SkiaSharp, `.NET 10`) for visual WYSIWYG layout editing, cover search, and live sync over LAN without XBDM.
- [`store_app/`](store_app/README.md) — Planned standalone **Metro-style catalog/store client** (`.xex`) supporting user-configured JSON catalogs.
- [`tools/`](tools/) — Developer XBDM utility (`xbdm_ctl.py`) used for debugging and deploying builds during development.

> **Note:** A layout editor is available directly on the console (`MetroLayoutEditor.xex`) for quick tweaks, but it is more limited and less convenient than **Metro360 Studio** on PC. Using **Metro360 Studio** is easier and recommended for full layout and library editing.

## Requirements

- **Console:** Xbox 360 with RGH / JTAG or BadUpdate (Freeboot) and DashLaunch installed.
- **Xbox 360 builds (`.xex`):** Locally installed Xbox 360 XDK with `$(XEDK)` environment variable configured.
- **Desktop Studio:** `.NET 10` SDK (or run the compiled standalone executable from `studio/build_release.ps1`).

## Quick Start

1. **Build the plugin and on-console editor** (requires `$(XEDK)`):
   ```powershell
   .\plugin\build.ps1
   .\editor_app\build.ps1
   ```
2. **Deploy to console HDD:**
   - Copy `plugin\Build\metro360-redux.xex` to `Hdd1:\Plugins\metro360-redux.xex`.
   - Copy `editor_app\Build\MetroLayoutEditor.xex` to `Hdd1:\Plugins\metro360\editor\MetroLayoutEditor.xex` (along with runtime assets from `editor_app\assets\`).
   - Add the plugin in `launch.ini`:
     ```ini
     [Plugins]
     plugin1 = Hdd1:\Plugins\metro360-redux.xex
     ```
3. **Optional — build Metro360 Studio** (Windows / Linux / macOS):
   ```powershell
   .\studio\build_release.ps1
   ```

## License & Clean-Room Policy

Released under the [MIT License](LICENSE). This repository contains **only original source code and documentation** and intentionally excludes:
- Microsoft binaries (`dash.xex`, `*.lex`, `*.xzp`, `*.xtt`, `$SystemUpdate` dumps);
- Xbox 360 XDK headers, libraries, and tools;
- copyrighted content or commercial catalog links.
