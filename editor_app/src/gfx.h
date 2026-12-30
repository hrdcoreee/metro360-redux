#pragma once

#include <xtl.h>
#include <xui.h>
#include <xuirender.h>

enum FontSlot {
    FONT_13 = 0,
    FONT_15,
    FONT_18,
    FONT_21,
    FONT_26,
    FONT_32,
    FONT_15B,
    FONT_18B,
    FONT_21B,
    FONT_26B,
    FONT_32B,
    FONT_COUNT
};

enum IconSize {
    ICON_20 = 0,
    ICON_26,
    ICON_38,
    ICON_52,
    ICON_68,
    ICON_84,
    ICON_COUNT
};

enum TextAlign {
    ALIGN_LEFT   = 0,
    ALIGN_CENTER = 1,
    ALIGN_RIGHT  = 2,
};

struct GfxContext {
    IDirect3D9*           d3d;
    IDirect3DDevice9*     device;
    D3DPRESENT_PARAMETERS d3dpp;
    HXUIDC                dc;
    HXUIBRUSH             white_brush;
    HXUIBRUSH             cover_brush;
    UINT                  cover_w;
    UINT                  cover_h;
    char                  cover_cache_uri[160];
    HXUIFONT              fonts[FONT_COUNT];
    HXUIFONT              icon_fonts[ICON_COUNT];
    bool                  icons_ready;
    bool                  ready;

    bool Init();
    void BeginFrame();
    void EndFrame();

    void Rect(float x, float y, float w, float h, DWORD color);
    void RectOutline(float x, float y, float w, float h, float t, DWORD color);
    void SoftShadow(float x, float y, float w, float h);
    void GradV(float x, float y, float w, float h, DWORD top_col, DWORD bot_col, int steps);
    void TextUtf8(float x, float y, float w, float h, const char* utf8, FontSlot f, DWORD color, TextAlign align, bool shadow);
    void DrawIconCode(WCHAR codepoint, float cx, float cy, float size, DWORD color, bool shadow);
    void Glyph(const char* name, float cx, float cy, float size, DWORD fg, DWORD bg_cutout);
    void ButtonPill(float x, float y, const char* btn, const char* label, DWORD pill_color, DWORD text_color);
    bool DrawCoverImage(const char* file_uri, float x, float y, float w, float h);
    void InvalidateCoverCache();
};

inline DWORD ARGB(unsigned a, unsigned r, unsigned g, unsigned b) {
    return ((a & 0xFFu) << 24) | ((r & 0xFFu) << 16) | ((g & 0xFFu) << 8) | (b & 0xFFu);
}

inline DWORD LerpColor(DWORD c0, DWORD c1, float t) {
    if (t <= 0.0f) return c0;
    if (t >= 1.0f) return c1;
    unsigned a = static_cast<unsigned>(((c0 >> 24) & 0xFF) + (static_cast<int>((c1 >> 24) & 0xFF) - static_cast<int>((c0 >> 24) & 0xFF)) * t);
    unsigned r = static_cast<unsigned>(((c0 >> 16) & 0xFF) + (static_cast<int>((c1 >> 16) & 0xFF) - static_cast<int>((c0 >> 16) & 0xFF)) * t);
    unsigned g = static_cast<unsigned>(((c0 >> 8)  & 0xFF) + (static_cast<int>((c1 >> 8)  & 0xFF) - static_cast<int>((c0 >> 8)  & 0xFF)) * t);
    unsigned b = static_cast<unsigned>(( c0        & 0xFF) + (static_cast<int>( c1        & 0xFF) - static_cast<int>( c0        & 0xFF)) * t);
    return ARGB(a, r, g, b);
}
