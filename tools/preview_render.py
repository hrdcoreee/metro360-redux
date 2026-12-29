#!/usr/bin/env python3
"""Render crisp 512x512 RGB baseline JPEG preview cards for Xbox 360 Metro Settings tiles."""

from __future__ import annotations

import io
import os
from functools import lru_cache

from PIL import Image, ImageDraw, ImageFont

from layout_core import ICON_GLYPH_MAP, get_template, resolve_display_text


@lru_cache(maxsize=32)
def _load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    candidates = (
        [
            r"C:\Windows\Fonts\segoeuib.ttf",
            r"C:\Windows\Fonts\arialbd.ttf",
            r"C:\Windows\Fonts\DejaVuSans-Bold.ttf",
        ]
        if bold
        else [
            r"C:\Windows\Fonts\segoeui.ttf",
            r"C:\Windows\Fonts\arial.ttf",
            r"C:\Windows\Fonts\DejaVuSans.ttf",
        ]
    )
    for path in candidates:
        if os.path.isfile(path):
            try:
                return ImageFont.truetype(path, size=size)
            except OSError:
                continue
    return ImageFont.load_default()


def _make_vertical_gradient(w: int, h: int, stops: list[tuple[float, tuple[int, int, int]]]) -> Image.Image:
    img = Image.new("RGB", (w, h))
    draw = ImageDraw.Draw(img)
    for y in range(h):
        t = y / max(1, h - 1)
        for i in range(len(stops) - 1):
            t0, c0 = stops[i]
            t1, c1 = stops[i + 1]
            if t0 <= t <= t1:
                u = (t - t0) / max(1e-6, t1 - t0)
                col = tuple(int(c0[k] + (c1[k] - c0[k]) * u) for k in range(3))
                draw.line([(0, y), (w, y)], fill=col)
                break
    return img


def _draw_simple_glyph(draw: ImageDraw.ImageDraw, glyph: str, cx: int, cy: int, r: int, color: tuple[int, int, int]) -> None:
    """Draw clean minimalist white Metro vector icons inside preview tiles."""
    lw = max(2, r // 7)
    if glyph == "disc":
        draw.ellipse((cx - r, cy - r, cx + r, cy + r), fill=color)
        ir = max(3, r // 3)
        draw.ellipse((cx - ir, cy - ir, cx + ir, cy + ir), fill=(16, 124, 16))
    elif glyph == "gamepad":
        draw.rounded_rectangle((cx - r, cy - r * 0.55, cx + r, cy + r * 0.35), radius=max(4, r // 2), fill=color)
        draw.ellipse((cx - r * 1.0, cy - r * 0.2, cx - r * 0.25, cy + r * 0.72), fill=color)
        draw.ellipse((cx + r * 0.25, cy - r * 0.2, cx + r * 1.0, cy + r * 0.72), fill=color)
        draw.ellipse((cx - r * 0.56, cy - r * 0.16, cx - r * 0.22, cy + r * 0.18), fill=(16, 124, 16))
        draw.ellipse((cx + r * 0.22, cy - r * 0.22, cx + r * 0.56, cy + r * 0.12), fill=(16, 124, 16))
    elif glyph == "bag":
        draw.rounded_rectangle((cx - r * 0.78, cy - r * 0.5, cx + r * 0.78, cy + r * 0.9), radius=2, fill=color)
        draw.arc((cx - r * 0.45, cy - r * 1.0, cx + r * 0.45, cy - r * 0.15), 180, 0, fill=color, width=lw)
    elif glyph == "clock":
        draw.ellipse((cx - r, cy - r, cx + r, cy + r), outline=color, width=lw)
        draw.line([(cx, cy), (cx, cy - r * 0.55)], fill=color, width=lw)
        draw.line([(cx, cy), (cx + r * 0.45, cy + r * 0.15)], fill=color, width=lw)
    elif glyph == "grid":
        g = max(2, r // 4)
        sz = (r * 2 - g) // 2
        for ix in (0, 1):
            for iy in (0, 1):
                x0 = cx - r + ix * (sz + g)
                y0 = cy - r + iy * (sz + g)
                draw.rectangle((x0, y0, x0 + sz, y0 + sz), fill=color)
    elif glyph == "console":
        draw.rounded_rectangle((cx - r * 0.42, cy - r, cx + r * 0.42, cy + r), radius=2, fill=color)
        draw.ellipse((cx - r * 0.16, cy - r * 0.16, cx + r * 0.16, cy + r * 0.16), fill=(16, 124, 16))
    elif glyph == "hdd":
        draw.rounded_rectangle((cx - r * 0.9, cy - r * 0.55, cx + r * 0.9, cy + r * 0.55), radius=3, outline=color, width=lw)
        draw.line([(cx - r * 0.55, cy + r * 0.15), (cx + r * 0.25, cy + r * 0.15)], fill=color, width=lw)
        draw.ellipse((cx + r * 0.42, cy + r * 0.03, cx + r * 0.66, cy + r * 0.27), fill=color)
    elif glyph == "power":
        draw.arc((cx - r * 0.85, cy - r * 0.85, cx + r * 0.85, cy + r * 0.85), -55, 235, fill=color, width=lw)
        draw.line([(cx, cy - r * 0.95), (cx, cy - r * 0.1)], fill=color, width=lw)
    elif glyph == "wifi":
        for f in (0.95, 0.62):
            draw.arc((cx - r * f, cy - r * f * 0.6, cx + r * f, cy + r * f * 1.1), 215, 325, fill=color, width=lw)
        draw.ellipse((cx - lw, cy + r * 0.35 - lw, cx + lw, cy + r * 0.35 + lw), fill=color)
    elif glyph in ("gear", "sliders"):
        import math
        for k in range(8):
            ang = k * math.pi / 4.0
            tx = cx + math.cos(ang) * r * 0.78
            ty = cy + math.sin(ang) * r * 0.78
            tr = max(2, r * 0.22)
            draw.ellipse((tx - tr, ty - tr, tx + tr, ty + tr), fill=color)
        draw.ellipse((cx - r * 0.68, cy - r * 0.68, cx + r * 0.68, cy + r * 0.68), fill=color)
        draw.ellipse((cx - r * 0.28, cy - r * 0.28, cx + r * 0.28, cy + r * 0.28), fill=(16, 124, 16))
    elif glyph == "layout":
        draw.rectangle((cx - r, cy - r * 0.8, cx - r * 0.15, cy + r * 0.8), fill=color)
        draw.rectangle((cx + r * 0.05, cy - r * 0.8, cx + r, cy - r * 0.05), fill=color)
        draw.rectangle((cx + r * 0.05, cy + r * 0.15, cx + r, cy + r * 0.8), fill=color)
    elif glyph == "video" or glyph == "play":
        pts = [(cx - r * 0.45, cy - r * 0.65), (cx - r * 0.45, cy + r * 0.65), (cx + r * 0.7, cy)]
        draw.polygon(pts, fill=color)
    elif glyph == "music":
        draw.ellipse((cx - r * 0.75, cy + r * 0.25, cx - r * 0.1, cy + r * 0.85), fill=color)
        draw.line([(cx - r * 0.15, cy + r * 0.5), (cx - r * 0.15, cy - r * 0.8)], fill=color, width=lw)
        draw.line([(cx - r * 0.15, cy - r * 0.8), (cx + r * 0.65, cy - r * 0.5)], fill=color, width=lw)
        draw.line([(cx + r * 0.65, cy - r * 0.5), (cx + r * 0.65, cy + r * 0.35)], fill=color, width=lw)
        draw.ellipse((cx + r * 0.1, cy + r * 0.1, cx + r * 0.72, cy + r * 0.65), fill=color)
    else:
        draw.rounded_rectangle((cx - r * 0.75, cy - r * 0.75, cx + r * 0.75, cy + r * 0.75), radius=3, fill=color)


def _truncate_text(draw: ImageDraw.ImageDraw, text: str, font, max_w: int) -> str:
    if not text:
        return ""
    if draw.textlength(text, font=font) <= max_w:
        return text
    s = text
    while len(s) > 1 and draw.textlength(s + "…", font=font) > max_w:
        s = s[:-1]
    return s.rstrip() + "…"


def render_layout_preview_image(
    model: dict,
    title: str = "",
    subtitle: str = "",
    size: int = 512,
) -> Image.Image:
    """Render a crisp Metro-styled square preview card showing the default channel's exact XUR8 grid."""
    channels = model.get("channels") or []
    default_id = (model.get("defaultchannelid") or "").upper()
    active_ch = next((c for c in channels if c.get("id", "").upper() == default_id), channels[0] if channels else None)
    if active_ch is None:
        active_ch = {"id": "HOME", "description": "домашняя", "template": "epix://template6hd.xur", "slots": []}

    tpl = get_template(active_ch.get("template") or "epix://template6hd.xur")
    slots_data = active_ch.get("slots") or []

    # Dark card base (matches clean Metro Settings look)
    card = _make_vertical_gradient(
        size,
        size,
        [
            (0.0, (34, 38, 43)),
            (0.72, (20, 23, 27)),
            (1.0, (12, 14, 17)),
        ],
    )
    draw = ImageDraw.Draw(card)

    # Top Xbox green accent bar
    draw.rectangle((0, 0, size, 8), fill=(16, 124, 16))

    f_badge = _load_font(20, bold=True)
    f_sub = _load_font(17, bold=False)
    f_tab = _load_font(16, bold=True)
    f_tab_dim = _load_font(15, bold=False)
    f_tile = _load_font(14, bold=True)
    f_tile_sm = _load_font(12, bold=False)

    # Header badge
    badge_text = (tpl["short"] + "  •  " + tpl["name"]).upper()
    draw.text((28, 26), badge_text, fill=(138, 214, 108), font=f_badge)
    count_txt = f"{len(slots_data)}/{len(tpl['slots'])}"
    cw = draw.textlength(count_txt, font=f_badge)
    draw.text((size - 28 - cw, 26), count_txt, fill=(195, 200, 206), font=f_badge)

    if subtitle:
        sub_cut = _truncate_text(draw, subtitle, f_sub, size - 56)
        draw.text((28, 56), sub_cut, fill=(160, 166, 174), font=f_sub)

    # Center 16:9 miniature Xbox 360 dashboard screen
    scr_w = size - 56  # 456
    scr_h = int(round(scr_w * 9 / 16))  # 256
    scr_x = 28
    scr_y = 94

    # Subtle outer frame + soft shadow
    draw.rectangle((scr_x - 2, scr_y - 2, scr_x + scr_w + 2, scr_y + scr_h + 2), fill=(72, 78, 86))

    scr = _make_vertical_gradient(
        scr_w,
        scr_h,
        [
            (0.0, (66, 70, 75)),
            (0.58, (176, 180, 184)),
            (1.0, (148, 152, 158)),
        ],
    )
    sd = ImageDraw.Draw(scr)

    # Tab strip inside miniature screen
    tx = 28
    ty = 20
    for ch in channels[:5]:
        label = resolve_display_text(ch.get("description") or ch.get("id") or "")
        is_active = ch is active_ch
        font = f_tab if is_active else f_tab_dim
        col = (255, 255, 255) if is_active else (206, 210, 214)
        sd.text((tx, ty), label, fill=col, font=font)
        tx += int(sd.textlength(label, font=font)) + 18
        if tx > scr_w - 30:
            break

    # Scale exact XUR8 container rect into the miniature 16:9 screen
    grid_max_w = scr_w - 56
    grid_max_h = scr_h - 90
    scale = min(grid_max_w / tpl["container_w"], grid_max_h / tpl["container_h"])
    gw = tpl["container_w"] * scale
    gh = tpl["container_h"] * scale
    gx = (scr_w - gw) / 2
    gy = 52 + (grid_max_h - gh) / 2

    for i, rect in enumerate(tpl["slots"]):
        rx0 = gx + rect["x"] * scale
        ry0 = gy + rect["y"] * scale
        rx1 = rx0 + rect["w"] * scale
        ry1 = ry0 + rect["h"] * scale
        rw = rx1 - rx0
        rh = ry1 - ry0

        if i < len(slots_data):
            sl = slots_data[i]
            enabled = sl.get("enabled", True)
            is_hero = rect.get("hero", False)
            if not enabled:
                fill = (98, 108, 102)
            elif i == 0:
                fill = (32, 158, 30)  # focused highlight
            elif is_hero:
                fill = (18, 138, 18)
            else:
                fill = (16, 124, 16)
            sd.rectangle((rx0, ry0, rx1, ry1), fill=fill)
            # Subtle inner highlight on top edge
            sd.line([(rx0, ry0), (rx1, ry0)], fill=(96, 204, 72) if enabled else (130, 136, 132), width=1)

            # Glyph
            defpath = (sl.get("definitionpath") or "").lower()
            icon_key = (sl.get("icon") or "").lower()
            glyph = "disc" if "discintray" in defpath else ICON_GLYPH_MAP.get(icon_key, "grid")
            gr = int(max(6, min(rw, rh) * 0.22))
            gcx = int((rx0 + rx1) / 2)
            gcy = int((ry0 + ry1) / 2 - (7 if rh >= 58 else 4))
            _draw_simple_glyph(sd, glyph, gcx, gcy, gr, (248, 252, 248))

            # Label if tall enough
            if rh >= 42:
                label = resolve_display_text(sl.get("description") or sl.get("name") or "")
                lf = f_tile if rw >= 95 else f_tile_sm
                ltxt = _truncate_text(sd, label, lf, int(rw - 10))
                sd.text((int(rx0 + 6), int(ry1 - (20 if rw >= 95 else 17))), ltxt, fill=(245, 250, 245), font=lf)
        else:
            # Empty slot outline
            sd.rectangle((rx0, ry0, rx1, ry1), fill=(120, 124, 128), outline=(165, 170, 175), width=1)

    # Bottom mini "(A) Выбрать" indicator
    sd.ellipse((28, scr_h - 20, 40, scr_h - 8), fill=(52, 198, 42))
    sd.text((46, scr_h - 22), "Выбрать", fill=(238, 242, 244), font=f_tile_sm)

    card.paste(scr, (scr_x, scr_y))

    # Subtle divider above the reserved Xbox 360 caption zone (~130px bottom band)
    draw.line([(28, 372), (size - 28, 372)], fill=(54, 62, 70), width=1)
    if title:
        f_title = _load_font(18, bold=True)
        # Keep caption crisp in the bottom-right corner? No — Xbox overlays white text at bottom-left,
        # so keep lower ~120px clean dark with only a subtle tab summary above it!
        tabs_summary = "  •  ".join(
            resolve_display_text(c.get("description") or c.get("id") or "").upper()
            for c in channels[:4]
        )
        tcut = _truncate_text(draw, tabs_summary, _load_font(14, bold=False), size - 56)
        draw.text((28, 384), tcut, fill=(130, 138, 148), font=_load_font(14, bold=False))
        _ = f_title

    return card.convert("RGB")


def render_layout_preview_jpeg_bytes(
    model: dict,
    title: str = "",
    subtitle: str = "",
    size: int = 512,
    quality: int = 92,
) -> bytes:
    img = render_layout_preview_image(model, title=title, subtitle=subtitle, size=size)
    buf = io.BytesIO()
    img.save(buf, format="JPEG", quality=quality, progressive=False, subsampling=0, optimize=False)
    return buf.getvalue()
