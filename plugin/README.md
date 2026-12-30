# plugin — DashLaunch Runtime Plugin for `dash.xex` (`2.0.17559.0`)

System `.xex` plugin loaded via DashLaunch (`launch.ini`) that patches **stock `dash.xex` in memory** without touching flash/NAND files.

See **[FEATURES.md](../FEATURES.md)** for the full feature list.

## What It Does

- Verifies and hooks `dash.xex` (`2.0.17559.0`) using in-memory PowerPC detours and kernel-pool (`ExAllocatePool` / `ExFreePool`) allocations for crash-free title transitions.
- Filters out ads/dead Xbox Live tiles and loads customizable `metro360:\dashhome.xml` layouts (including built-in tabs such as `social`).
- Injects custom games and apps directly into stock **My Games** / **My Apps** with portrait HD `438×600` boxart (`content.boxart`) and native app icons (`content.thumbnail`).
- Applies console-wide accent colors from `metro360:\accent.txt` and exposes **Settings → Dashboard Layout** presets.
- Hosts the isolated **LayoutSync** server on `TCP/UDP 36088` (strictly sandboxed to `metro360:\`, no XBDM required).

## Build

Requires a locally installed Xbox 360 XDK (`$(XEDK)` environment variable). XDK files are not included in this repository.

```powershell
.\build.ps1
```

Output: `Build\metro360-redux.xex`.

## Installation

Copy `Build\metro360-redux.xex` to `Hdd1:\Plugins\metro360-redux.xex` and register it in `launch.ini`:

```ini
[Plugins]
plugin1 = Hdd1:\Plugins\metro360-redux.xex
```

*(Always test new builds safely so you can disable the plugin from USB/HDD if needed.)*
