#!/usr/bin/env python3
"""Cross-platform packager for metro360-redux Xbox 360 release ZIP.

Produces a clean Plugins/ directory tree containing metro360-redux.xex,
MetroLayoutEditor.xex, fonts, XML manifests, presets, previews, and
README_INSTALL.txt — explicitly excluding personal runtime files
(accent.txt, library.json, covers/).
"""

import argparse
import hashlib
from pathlib import Path
import sys
import zipfile


INSTALL_TEXT = """metro360-redux — Xbox 360 Installation
======================================

1. Copy the `Plugins` folder from this archive to the root of your console HDD:
   Hdd1:\\Plugins\\metro360-redux.xex
   Hdd1:\\Plugins\\metro360\\...

2. Add the plugin to Hdd1:\\launch.ini under [Plugins]:
   [Plugins]
   plugin1 = Hdd1:\\Plugins\\metro360-redux.xex

3. Reboot the console (or launch via DashLaunch).

Note:
- Personal runtime files (accent.txt, library.json, covers/) are NOT included.
- You can manage layouts, accent colors, games, apps, and covers much more easily
  with Metro360 Studio on PC (TCP/UDP 36088, no XBDM required).
"""


def main() -> int:
    parser = argparse.ArgumentParser(description="Package metro360-redux Xbox 360 release ZIP.")
    parser.add_argument("--plugin", required=True, help="Path to metro360-redux.xex")
    parser.add_argument("--editor", required=True, help="Path to MetroLayoutEditor.xex")
    parser.add_argument("--out", required=True, help="Output ZIP path")
    args = parser.parse_args()

    repo_root = Path(__file__).resolve().parent.parent
    plugin_xex = Path(args.plugin)
    editor_xex = Path(args.editor)
    out_zip = Path(args.out)

    for req in (plugin_xex, editor_xex):
        if not req.is_file():
            sys.stderr.write(f"ERROR: required binary missing: {req}\n")
            return 1

    plugin_assets = repo_root / "plugin" / "assets"
    editor_assets = repo_root / "editor_app" / "assets"

    out_zip.parent.mkdir(parents=True, exist_ok=True)
    if out_zip.exists():
        out_zip.unlink()

    entries: list[tuple[Path, str]] = [
        (plugin_xex, "Plugins/metro360-redux.xex"),
        (editor_xex, "Plugins/metro360/editor/MetroLayoutEditor.xex"),
    ]

    for xml_name in ("dashhome.xml", "layouts.xml", "layouts_en.xml", "store.xml", "store_en.xml"):
        p = plugin_assets / xml_name
        if p.is_file():
            entries.append((p, f"Plugins/metro360/{xml_name}"))

    layouts_dir = plugin_assets / "layouts"
    if layouts_dir.is_dir():
        for p in sorted(layouts_dir.iterdir()):
            if p.is_file() and (p.suffix.lower() == ".xml" or p.name == "presets.json"):
                entries.append((p, f"Plugins/metro360/layouts/{p.name}"))

    previews_dir = plugin_assets / "previews"
    if previews_dir.is_dir():
        for p in sorted(previews_dir.glob("*.jpg")):
            if p.is_file():
                entries.append((p, f"Plugins/metro360/previews/{p.name}"))

    for font_name in ("font.ttf", "font_bold.ttf", "icons.ttf"):
        p = editor_assets / font_name
        if not p.is_file():
            sys.stderr.write(f"ERROR: required editor asset missing: {p}\n")
            return 1
        entries.append((p, f"Plugins/metro360/editor/{font_name}"))

    with zipfile.ZipFile(out_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for src, arcname in entries:
            zf.write(src, arcname=arcname)
        zf.writestr("README_INSTALL.txt", INSTALL_TEXT.encode("utf-8"))

    data = out_zip.read_bytes()
    sha = hashlib.sha256(data).hexdigest()
    print(f"PACKAGE_OK: {out_zip} ({len(data) / 1024.0:.1f} KB, {len(entries) + 1} entries, sha256={sha})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
