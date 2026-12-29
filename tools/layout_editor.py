#!/usr/bin/env python3
"""Local GUI web server for the Metro360 Redux Xbox 360 Dashboard Layout Editor."""

from __future__ import annotations

import argparse
import base64
import json
import os
import sys
import traceback
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

from layout_core import (
    ACTION_PRESETS,
    ACTIVE_DASHHOME_PATH,
    ICONS,
    LAYOUTS_DIR,
    LAYOUTS_MANIFEST_PATH,
    PREVIEWS_DIR,
    RES_STRINGS,
    TEMPLATES,
    build_dashhome_xml,
    build_layouts_manifest_xml,
    load_presets_index,
    parse_dashhome_xml,
    sanitize_preset_id,
    save_presets_index,
)
from preview_render import render_layout_preview_jpeg_bytes
from xbdm_ctl import (
    xbdm_atomic_upload_bytes,
    xbdm_mkdir,
    xbdm_ping,
    xbdm_pull_bytes,
)

UI_HTML_PATH = os.path.join(TOOLS_DIR, "layout_editor_ui.html")
DEFAULT_XBOX_HOST = "192.168.1.138"


def _ensure_presets_dir():
    os.makedirs(LAYOUTS_DIR, exist_ok=True)
    os.makedirs(PREVIEWS_DIR, exist_ok=True)


class EditorHandler(BaseHTTPRequestHandler):
    default_xbox_host = DEFAULT_XBOX_HOST

    def log_message(self, format: str, *args) -> None:
        # Keep console output crisp
        pass

    def _send_json(self, payload: dict, status: int = 200) -> None:
        raw = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(raw)

    def _send_bytes(self, data: bytes, content_type: str, status: int = 200) -> None:
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def _read_json(self) -> dict:
        length = int(self.headers.get("Content-Length") or "0")
        raw = self.rfile.read(length) if length > 0 else b"{}"
        return json.loads(raw.decode("utf-8"))

    def do_GET(self) -> None:
        parsed = urlparse(self.path)
        path = parsed.path

        try:
            if path in ("/", "/index.html"):
                with open(UI_HTML_PATH, "rb") as f:
                    return self._send_bytes(f.read(), "text/html; charset=utf-8")

            if path == "/api/catalog":
                return self._send_json(
                    {
                        "templates": TEMPLATES,
                        "icons": ICONS,
                        "actions": ACTION_PRESETS,
                        "res_strings": RES_STRINGS,
                        "default_xbox_host": self.default_xbox_host,
                    }
                )

            if path == "/api/presets":
                presets = load_presets_index()
                enriched = []
                for p in presets:
                    pid = p["id"]
                    jpg_path = os.path.join(PREVIEWS_DIR, p.get("preview") or f"{pid}.jpg")
                    thumb = ""
                    if os.path.isfile(jpg_path):
                        with open(jpg_path, "rb") as f:
                            thumb = "data:image/jpeg;base64," + base64.b64encode(f.read()).decode("ascii")
                    enriched.append({**p, "thumb": thumb})
                return self._send_json({"presets": enriched})

            if path.startswith("/api/preset/"):
                pid = sanitize_preset_id(path[len("/api/preset/") :])
                presets = load_presets_index()
                entry = next((p for p in presets if p["id"] == pid), None)
                fname = entry["file"] if entry else f"{pid}.xml"
                xml_path = os.path.join(LAYOUTS_DIR, fname)
                if not os.path.isfile(xml_path):
                    return self._send_json({"error": f"Preset not found: {pid}"}, 404)
                with open(xml_path, "r", encoding="utf-8") as f:
                    xml_text = f.read()
                model = parse_dashhome_xml(xml_text)
                return self._send_json(
                    {
                        "preset": entry or {"id": pid, "title": pid, "subtitle": "", "file": fname, "preview": f"{pid}.jpg"},
                        "model": model,
                        "xml": xml_text,
                    }
                )

            return self._send_json({"error": "Not found"}, 404)
        except Exception as exc:
            traceback.print_exc()
            return self._send_json({"error": str(exc)}, 500)

    def do_POST(self) -> None:
        parsed = urlparse(self.path)
        path = parsed.path

        try:
            body = self._read_json()

            if path == "/api/parse_xml":
                xml_text = body.get("xml") or ""
                model = parse_dashhome_xml(xml_text)
                return self._send_json({"model": model})

            if path == "/api/render_xml":
                model = body.get("model") or {}
                xml_text = build_dashhome_xml(model)
                return self._send_json({"xml": xml_text})

            if path == "/api/preview_jpg":
                model = body.get("model") or {}
                title = str(body.get("title") or "")
                subtitle = str(body.get("subtitle") or "")
                jpg = render_layout_preview_jpeg_bytes(model, title=title, subtitle=subtitle, size=512, quality=92)
                return self._send_bytes(jpg, "image/jpeg")

            if path == "/api/save_preset":
                _ensure_presets_dir()
                raw_id = body.get("id") or body.get("title") or "custom"
                pid = sanitize_preset_id(str(raw_id))
                title = (str(body.get("title") or pid)).strip()
                subtitle = (str(body.get("subtitle") or "")).strip()
                model = body.get("model") or {}
                set_active = bool(body.get("set_active", False))

                xml_name = f"{pid}.xml"
                jpg_name = f"{pid}.jpg"
                xml_text = build_dashhome_xml(model)
                jpg_bytes = render_layout_preview_jpeg_bytes(model, title=title, subtitle=subtitle, size=512, quality=92)

                with open(os.path.join(LAYOUTS_DIR, xml_name), "w", encoding="utf-8", newline="\n") as f:
                    f.write(xml_text)
                with open(os.path.join(PREVIEWS_DIR, jpg_name), "wb") as f:
                    f.write(jpg_bytes)

                presets = load_presets_index()
                existing = next((p for p in presets if p["id"] == pid), None)
                entry = {
                    "id": pid,
                    "title": title,
                    "subtitle": subtitle,
                    "file": xml_name,
                    "preview": jpg_name,
                    "builtin": existing.get("builtin", False) if existing else False,
                }
                if existing:
                    idx = presets.index(existing)
                    presets[idx] = entry
                else:
                    presets.append(entry)
                save_presets_index(presets)

                layouts_xml = build_layouts_manifest_xml(presets)
                with open(LAYOUTS_MANIFEST_PATH, "w", encoding="utf-8", newline="\n") as f:
                    f.write(layouts_xml)

                if set_active:
                    with open(ACTIVE_DASHHOME_PATH, "w", encoding="utf-8", newline="\n") as f:
                        f.write(xml_text)

                return self._send_json(
                    {
                        "ok": True,
                        "preset": entry,
                        "thumb": "data:image/jpeg;base64," + base64.b64encode(jpg_bytes).decode("ascii"),
                    }
                )

            if path == "/api/delete_preset":
                pid = sanitize_preset_id(str(body.get("id") or ""))
                presets = load_presets_index()
                if len(presets) <= 1:
                    return self._send_json({"error": "Нельзя удалить последний пресет"}, 400)
                target = next((p for p in presets if p["id"] == pid), None)
                if not target:
                    return self._send_json({"error": "Пресет не найден"}, 404)
                presets = [p for p in presets if p["id"] != pid]
                save_presets_index(presets)
                for pth in (
                    os.path.join(LAYOUTS_DIR, target.get("file") or f"{pid}.xml"),
                    os.path.join(PREVIEWS_DIR, target.get("preview") or f"{pid}.jpg"),
                ):
                    if os.path.isfile(pth):
                        try:
                            os.remove(pth)
                        except OSError:
                            pass
                layouts_xml = build_layouts_manifest_xml(presets)
                with open(LAYOUTS_MANIFEST_PATH, "w", encoding="utf-8", newline="\n") as f:
                    f.write(layouts_xml)
                return self._send_json({"ok": True})

            if path == "/api/xbdm/ping":
                host = (body.get("host") or self.default_xbox_host).strip()
                info = xbdm_ping(host)
                return self._send_json(info)

            if path == "/api/xbdm/pull":
                host = (body.get("host") or self.default_xbox_host).strip()
                raw = xbdm_pull_bytes(host, r"HDD:\Plugins\metro360\dashhome.xml")
                if raw is None:
                    return self._send_json({"error": "Не удалось прочитать HDD:\\Plugins\\metro360\\dashhome.xml"}, 404)
                xml_text = raw.decode("utf-8", errors="replace")
                model = parse_dashhome_xml(xml_text)
                return self._send_json({"ok": True, "xml": xml_text, "model": model})

            if path == "/api/xbdm/deploy_active":
                host = (body.get("host") or self.default_xbox_host).strip()
                model = body.get("model") or {}
                reload_dash = bool(body.get("reload", False))
                xml_text = build_dashhome_xml(model)
                xml_bytes = xml_text.encode("utf-8")

                with open(ACTIVE_DASHHOME_PATH, "w", encoding="utf-8", newline="\n") as f:
                    f.write(xml_text)

                res = xbdm_atomic_upload_bytes(host, xml_bytes, r"HDD:\Plugins\metro360\dashhome.xml")
                if reload_dash:
                    # Fast cold-free dash reload via magicboot (stock dash.xex)
                    from xbdm_ctl import XbdmClient
                    with XbdmClient(host, timeout=5.0) as c:
                        c.command("magicboot")
                return self._send_json({"ok": True, "deployed": res, "reloaded": reload_dash})

            if path == "/api/xbdm/deploy_presets":
                host = (body.get("host") or self.default_xbox_host).strip()
                presets = load_presets_index()
                xbdm_mkdir(host, r"HDD:\Plugins\metro360\layouts")
                xbdm_mkdir(host, r"HDD:\Plugins\metro360\previews")

                uploaded = []
                layouts_xml = build_layouts_manifest_xml(presets).encode("utf-8")
                with open(LAYOUTS_MANIFEST_PATH, "wb") as f:
                    f.write(layouts_xml)
                uploaded.append(xbdm_atomic_upload_bytes(host, layouts_xml, r"HDD:\Plugins\metro360\layouts.xml"))

                for p in presets:
                    fname = p.get("file") or f"{p['id']}.xml"
                    jname = p.get("preview") or f"{p['id']}.jpg"
                    xml_path = os.path.join(LAYOUTS_DIR, fname)
                    jpg_path = os.path.join(PREVIEWS_DIR, jname)
                    if os.path.isfile(xml_path):
                        with open(xml_path, "rb") as f:
                            uploaded.append(
                                xbdm_atomic_upload_bytes(host, f.read(), rf"HDD:\Plugins\metro360\layouts\{fname}")
                            )
                    if os.path.isfile(jpg_path):
                        with open(jpg_path, "rb") as f:
                            uploaded.append(
                                xbdm_atomic_upload_bytes(host, f.read(), rf"HDD:\Plugins\metro360\previews\{jname}")
                            )

                return self._send_json({"ok": True, "count": len(uploaded), "files": uploaded})

            return self._send_json({"error": "Not found"}, 404)
        except Exception as exc:
            traceback.print_exc()
            return self._send_json({"error": str(exc)}, 500)


def main() -> int:
    parser = argparse.ArgumentParser(description="Metro360 Redux GUI Layout Editor")
    parser.add_argument("--port", type=int, default=8765, help="Local HTTP port (default: 8765)")
    parser.add_argument("--host-xbox", default=DEFAULT_XBOX_HOST, help="Default Xbox 360 IP")
    parser.add_argument("--no-browser", action="store_true", help="Do not open browser automatically")
    args = parser.parse_args()

    EditorHandler.default_xbox_host = args.host_xbox
    server = ThreadingHTTPServer(("127.0.0.1", args.port), EditorHandler)
    url = f"http://127.0.0.1:{args.port}/"
    print(f"Metro360 Redux Layout Editor running at {url}")
    print(f"Default Xbox 360 host: {args.host_xbox}")
    print("Press Ctrl+C to stop.")

    if not args.no_browser:
        webbrowser.open(url)

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nStopping editor...")
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
