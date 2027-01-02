# metro360-redux

**English** | [Русский](README_RU.md)

A clean-room mod suite for the **stock Xbox 360 Metro Dashboard (`2.0.17559.0`)** targeting **RGH / JTAG / BadUpdate (Freeboot)** consoles — completely in memory, with **zero NAND/flash modifications**.

For a full list of implemented and planned capabilities, see **[FEATURES.md](FEATURES.md)**.

## Overview

`metro360-redux` preserves the native speed, look, and feel of the official Xbox 360 Metro UI while replacing dead Xbox Live tiles and ads with a customizable home layout, custom games/apps integration directly inside the stock library pages, console-wide accent color theming, and seamless editing tools both on the console and from a desktop PC.

## Repository Structure

- [`plugin/`](plugin/README.md) — System **DashLaunch plugin** (`metro360-redux.xex`) built with open-source **`xenosworks/xsdk`** (GCC 15.3, zero Microsoft XDK, zero FPU/VMX) that installs in-memory PowerPC hooks when `dash.xex 2.0.17559.0` loads, injects custom games/apps and accent colors, and hosts an isolated `LayoutSync` server (`TCP/UDP 36088`).
- [`editor_app/`](editor_app/) — Native **60 FPS on-console editor** (`MetroLayoutEditor.xex`) built with **`xenosworks/xsdk`** (direct Xenos GPU + GLSL shaders + `stb_truetype`/`stb_image`) for editing layouts, accent colors, and the Games/Apps library with a controller.
- [`studio/`](studio/) — Cross-platform desktop companion **Metro360 Studio** (C# + Avalonia 11 + SkiaSharp, `.NET 10`) for visual WYSIWYG layout editing, cover search, and live sync over LAN without XBDM.
- [`store_app/`](store_app/README.md) — Planned standalone **Metro-style catalog/store client** (`.xex`) supporting user-configured JSON catalogs.
- [`tools/`](tools/) — Developer XBDM utility (`xbdm_ctl.py`) used for debugging and deploying builds during development.

> **Note:** A layout editor is available directly on the console (`MetroLayoutEditor.xex`) for quick tweaks, but it is more limited and less convenient than **Metro360 Studio** on PC. Using **Metro360 Studio** is easier and recommended for full layout and library editing.

## Requirements

- **Console:** Xbox 360 with RGH / JTAG or BadUpdate (Freeboot) and DashLaunch installed.
- **Xbox 360 builds (`.xex`):** Open-source **[`xenosworks/xsdk`](https://github.com/xenosworks/xsdk)** (`powerpc-xsdk-elf` GCC 15.3 + CMake + Ninja + Python 3 + `glslang`) on Linux/WSL — **no Microsoft XDK required**.
- **Desktop Studio:** `.NET 10` SDK (or run the compiled standalone executable from `studio/build_release.ps1`).

## Quick Start

1. **Automated builds (GitHub Actions CI):**
   - Run the **Build xsdk Toolchain** workflow once (`workflow_dispatch`) to cache/publish the prebuilt `powerpc-xsdk-elf` toolchain.
   - Every push to `main` builds `metro360-redux.xex`, `MetroLayoutEditor.xex`, `metro360-redux-xbox360.zip`, and Windows/Linux **Metro360 Studio** ZIPs automatically on `ubuntu-latest`.
   - Pushing a `v*` tag creates a GitHub Release with `SHA256SUMS.txt`.
2. **Local Xbox 360 builds (Linux / WSL with `xsdk` installed):**
   ```bash
   cmake -S plugin -B build/plugin -G Ninja -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk.cmake"
   cmake --build build/plugin

   cmake -S editor_app -B build/editor -G Ninja -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk.cmake"
   cmake --build build/editor

   python3 scripts/package_xbox.py \
     --plugin build/plugin/metro360-redux.xex \
     --editor build/editor/MetroLayoutEditor.xex \
     --out dist/metro360-redux-xbox360.zip
   ```
3. **Deploy to console HDD:**
   - Extract `dist/metro360-redux-xbox360.zip` (`Plugins/` folder) to `Hdd1:\`.
   - Add the plugin in `launch.ini`:
     ```ini
     [Plugins]
     plugin1 = Hdd1:\Plugins\metro360-redux.xex
     ```
4. **Optional — build Metro360 Studio locally** (Windows / Linux / macOS):
   ```powershell
   .\studio\build_release.ps1
   ```

## License & Clean-Room Policy

Released under the [MIT License](LICENSE). This repository contains **only original source code and documentation** and intentionally excludes:
- Microsoft binaries (`dash.xex`, `*.lex`, `*.xzp`, `*.xtt`, `$SystemUpdate` dumps);
- Xbox 360 XDK headers, libraries, and tools;
- copyrighted content or commercial catalog links.
