#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <xsdk/gpu.h>
#include <xsdk/present.h>
#include <xsdk/shader.h>
#include <xsdk/texture.h>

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

enum TextAlign {
    ALIGN_LEFT   = 0,
    ALIGN_CENTER = 1,
    ALIGN_RIGHT  = 2,
};

struct AtlasGlyph {
    uint32_t codepoint;
    float    u0, v0, u1, v1;
    float    xoff, yoff;
    float    w, h;
    float    advance;
};

struct FontAtlas {
    XsdkTexture tex;
    bool        ready;
    float       base_px;
    float       ascent;
    float       descent;
    AtlasGlyph* glyphs;
    int         glyph_count;
    int         glyph_cap;
};

struct GfxContext {
    uint32_t          fb_w;
    uint32_t          fb_h;
    uint32_t          fb_addr;

    XsdkShader        vs;
    XsdkShader        ps;
    XsdkBlendState    blend_alpha;
    XsdkSamplerState  samp_linear;
    XsdkSamplerState  samp_point;

    XsdkTexture       white_tex;
    XsdkTexture       cover_tex;
    bool              cover_loaded;
    char              cover_cache_uri[160];

    FontAtlas         font_reg;
    FontAtlas         font_bold;
    FontAtlas         font_icons;
    bool              icons_ready;

    volatile uint32_t* vbo[2];
    uint32_t          vbo_addr[2];
    uint32_t          vbo_fence[2];
    int               frame_idx;
    uint32_t          vert_count;
    uint32_t          batch_start;
    const XsdkTexture* cur_tex;
    bool              cur_clamp;

    bool              ready;

    bool Init();
    void Shutdown();
    void BeginFrame();
    void EndFrame();

    void Rect(float x, float y, float w, float h, uint32_t color);
    void RectOutline(float x, float y, float w, float h, float t, uint32_t color);
    void SoftShadow(float x, float y, float w, float h);
    void GradV(float x, float y, float w, float h, uint32_t top_col, uint32_t bot_col, int steps);
    void TextUtf8(float x, float y, float w, float h, const char* utf8, FontSlot f, uint32_t color, TextAlign align, bool shadow);
    void DrawIconCode(uint16_t codepoint, float cx, float cy, float size, uint32_t color, bool shadow);
    void Glyph(const char* name, float cx, float cy, float size, uint32_t fg, uint32_t bg_cutout);
    void ButtonPill(float x, float y, const char* btn, const char* label, uint32_t pill_color, uint32_t text_color);
    bool DrawCoverImage(const char* file_uri, float x, float y, float w, float h);
    void InvalidateCoverCache();

private:
    void SetTexture(const XsdkTexture* tex, bool clamp);
    void FlushBatch();
    void PushQuad(float x0, float y0, float x1, float y1,
                  float u0, float v0, float u1, float v1,
                  uint32_t c_top, uint32_t c_bot);
};

inline uint32_t ARGB(unsigned a, unsigned r, unsigned g, unsigned b) {
    return ((a & 0xFFu) << 24) | ((r & 0xFFu) << 16) | ((g & 0xFFu) << 8) | (b & 0xFFu);
}

inline uint32_t LerpColor(uint32_t c0, uint32_t c1, float t) {
    if (t <= 0.0f) return c0;
    if (t >= 1.0f) return c1;
    unsigned a = static_cast<unsigned>(((c0 >> 24) & 0xFF) + (static_cast<int>((c1 >> 24) & 0xFF) - static_cast<int>((c0 >> 24) & 0xFF)) * t);
    unsigned r = static_cast<unsigned>(((c0 >> 16) & 0xFF) + (static_cast<int>((c1 >> 16) & 0xFF) - static_cast<int>((c0 >> 16) & 0xFF)) * t);
    unsigned g = static_cast<unsigned>(((c0 >> 8)  & 0xFF) + (static_cast<int>((c1 >> 8)  & 0xFF) - static_cast<int>((c0 >> 8)  & 0xFF)) * t);
    unsigned b = static_cast<unsigned>(( c0        & 0xFF) + (static_cast<int>( c1        & 0xFF) - static_cast<int>( c0        & 0xFF)) * t);
    return ARGB(a, r, g, b);
}
