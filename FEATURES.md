# Features

**English** | [Русский](FEATURES_RU.md)

Complete feature breakdown for **metro360-redux**.

---

## DashLaunch Runtime Plugin (`plugin/`)

- **100% in-memory patching (`dash.xex 2.0.17559.0`):** Installs PowerPC hooks at runtime with zero modifications to flash/NAND files.
- **Title-transition stability:** Uses Xbox kernel pool allocations (`ExAllocatePool` / `ExFreePool`) across plugin systems so launching games and returning to `dash.xex` never hits destroyed CRT heaps.
- **Ad-free Metro home layout:** Replaces dead Xbox Live promo tiles with a fully customizable `dashhome.xml` layout while preserving built-in tabs such as `social`.
- **Direct local `.xex` and STFS launching:** Supports launching custom homebrew `.xex` binaries and `@stfs:` packages (GOD/XBLA) directly from dashboard tiles and library entries.
- **Stock Library injection (`My Games` / `My Apps`):**
  - Injects custom games and applications straight into the native **My Games** (`gameslibrary:`) and **My Apps** (`applibrary:`) dashboard sections — no fake separate pages.
  - Supports **full-bleed HD portrait boxart (`438×600`)** for games via `content.boxart` (`SlotImage`) while keeping crisp centered native icons/tiles (`content.thumbnail` / `ImagePath`) for applications without covers.
- **Console-wide Accent Color theming:** Reads `metro360:\accent.txt` (6-char hex RGB) and applies the custom accent palette across stock dashboard tiles and UI elements.
- **In-Settings Dashboard Layout switcher:** Exposes presets with `512×512` JPEG previews directly under **Settings → Dashboard Layout**; selecting a card atomically updates `metro360:\dashhome.xml` and reloads `dash.xex`.
- **Automatic RU / EN localization:** Adapts injected labels and UI text automatically based on the console's configured language.
- **Isolated `LayoutSync` server (`TCP/UDP 36088`):**
  - Works without XBDM enabled.
  - UDP broadcast discovery (`METRO360_HELLO`) reports console status and current accent color.
  - Strictly sandboxed to layout, library, cover, and accent files inside `metro360:\` (`dashhome.xml`, `layouts.xml`, `layouts/*.xml`, `previews/*.jpg`, `library.json`, `covers/*`, `accent.txt`).
  - Supports live `RELOAD` without requiring a console reboot.

---

## On-Console Native Editor (`editor_app/` — `MetroLayoutEditor.xex`)

> **Note:** While this on-console editor works for quick adjustments with a controller, it is more limited than **Metro360 Studio** on PC. For full layout, cover, and library management, **Metro360 Studio** is easier and recommended.

- **Native 60 FPS Metro UI:** Built with Direct3D 9 + `XuiRender`, SIL OFL OpenSans (full Cyrillic support), and MIT Phosphor Fill vector icons.
- **Complete layout editing with a controller:**
  - All **6 XUR8 grid templates** with live animated focus scaling and authentic Metro sheen/shadow rendering.
  - **68 built-in icons** and **22 action presets**.
  - Add, rename, reorder/swap, enable/disable, and delete tabs and slots.
  - Automatic per-channel `<slot><name>` deduplication so Epix displays every tile cleanly.
  - Built-in **HDD `.xex` scanner** and system keyboard (`XShowKeyboardUI`).
  - On-console **`512×512` JPEG preset preview generation** using `stb_image_write`.
- **Console Accent Color picker:** 10 curated presets plus fine-grained **RGB sliders** (`D-Pad ±8`, `LB/RB ±1`) with live preview and instant apply to dashboard.
- **Split-pane Games & Apps Library Manager:**
  - Live cover preview pane with proper UV-mapped `XuiRender` texture brush scaling.
  - Full UTF-8 JSON parsing including `\uXXXX` and surrogate-pair escape decoding.
  - **9-action inspector:** Rename, Edit TitleID (8 hex), Browse `.xex` on HDD/USB, Download Cover (Xbox CDN), Choose Icon, Clear Cover, Move between Games/Apps, Pin to Dashboard Tab, Delete.
  - **Interactive HDD/USB `.xex` file browser** (supports `hdd1:` and `usb0:`) with automatic TitleID extraction and title inference.
  - **Auto-scanner** for GOD/XBLA packages (`hdd1:\Content\0000000000000000\...`) and `.xex` titles across HDD/USB folders.
  - **Batch cover downloader** over HTTP (`download.xbox.com`) and one-button apply to dashboard.
- **Automatic RU / EN localization:** Matches the console language automatically.

---

## Desktop Companion (`studio/` — Metro360 Studio)

- **Cross-platform single-file app:** Built with **C# + Avalonia 11 + SkiaSharp (`.NET 10`)** for Windows, Linux, and macOS (no Python or browser required).
- **WYSIWYG visual layout editor:** Live preview of Metro tabs, built-in `social` tab, XUR8 grids, tiles, icons, and custom actions with per-channel slot-name deduplication.
- **Zero-config Xbox 360 connection (no XBDM):**
  - Automatic LAN discovery via **UDP broadcast (`36088`)**.
  - Live upload & hot-reload of layouts, presets, previews, accent colors, and library entries over **TCP `36088`**.
- **Offline USB export:** Exports a ready-to-copy `Plugins\metro360\...` folder tree for offline consoles.
- **Games & Apps Library manager:**
  - Pull library, covers, and active accent color directly from the Xbox 360.
  - Add custom games/apps with a **remote Xbox `.xex` browser**.
  - **Automatic HD cover search & download** (`XboxUnity`, Steam `600×900_2x`, Xbox CDN) producing `438×600` portrait game covers and `512×512` app tiles.
  - Safe empty-list handling and clear-cover controls.
- **Accent Color sync:** Reads, edits, previews, and pushes the console accent color directly over `LayoutSync`.
- **Bilingual RU / EN interface.**

---

## Standalone Store Client (`store_app/` — Planned)

- Lightweight Metro-style `.xex` catalog/store app launched directly from a dashboard tile.
- User-configurable JSON catalog format (`catalog.example.json`) supporting open/homebrew indexes without Xbox Live authentication.
- Planned direct downloads with progress bar and SHA-256 verification.
