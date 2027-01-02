#include "gfx.h"
#include "kernel_mount.h"
#include "MetroLayoutEditor_shaders.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb_image.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

namespace {

const uint32_t kMaxVertsPerFrame = 24576;
const uint32_t kVertFloats       = 8;  // x, y, u, v, r, g, b, a
const uint32_t kVertStrideBytes  = kVertFloats * sizeof(float);
const uint32_t kVboBytes         = kMaxVertsPerFrame * kVertStrideBytes;
const int      kAtlasW           = 1024;
const int      kAtlasH           = 512;

static float g_staging_verts[kMaxVertsPerFrame * kVertFloats];

static const XsdkVertexElement kUiLayout[] = {
    { XSDK_USAGE_POSITION, 0, XSDK_VERTEX_FLOAT2, 0,  0, { 0, 0, 0, 0 }, false },
    { XSDK_USAGE_COLOR,    0, XSDK_VERTEX_FLOAT4, 0, 16, { 0, 0, 0, 0 }, false },
    { XSDK_USAGE_TEXCOORD, 0, XSDK_VERTEX_FLOAT2, 0,  8, { 0, 0, 0, 0 }, false },
};

static const uint32_t kIconCodepoints[] = {
    0xE18A, // filled circle for Xbox face buttons
    0xE26E, 0xE564, 0xE416, 0xE19A, 0xE464, 0xEA08, 0xE29E, 0xE3DA,
    0xE6D6, 0xE3B4, 0xE4EA, 0xE288, 0xE4DA, 0xE3D0, 0xE340, 0xE2CA,
    0xE4C4, 0xE68E, 0xE058, 0xE5D4, 0xE30C, 0xE754, 0xE46A, 0xE2FA,
    0xE40C, 0xE3D4, 0xE4F6, 0xE3E2, 0xE168, 0xE2F0, 0xE3E8, 0xE4E0,
    0xE276, 0xE9B2, 0xE560, 0xE6A2, 0xE3DE, 0xE272, 0xE434, 0xE094,
    0xE256, 0xE182,
};

static uint16_t CodepointForGlyph(const char* name) {
    if (!name) return 0xE464;
    if (strcmp(name, "gamepad") == 0) return 0xE26E;
    if (strcmp(name, "disc")    == 0) return 0xE564;
    if (strcmp(name, "bag")     == 0) return 0xE416;
    if (strcmp(name, "clock")   == 0) return 0xE19A;
    if (strcmp(name, "grid")    == 0) return 0xE464;
    if (strcmp(name, "console") == 0) return 0xEA08;
    if (strcmp(name, "hdd")     == 0) return 0xE29E;
    if (strcmp(name, "power")   == 0) return 0xE3DA;
    if (strcmp(name, "layout")  == 0) return 0xE6D6;
    if (strcmp(name, "edit")    == 0) return 0xE3B4;
    if (strcmp(name, "wifi")    == 0) return 0xE4EA;
    if (strcmp(name, "globe")   == 0) return 0xE288;
    if (strcmp(name, "video")   == 0) return 0xE4DA;
    if (strcmp(name, "play")    == 0) return 0xE3D0;
    if (strcmp(name, "music")   == 0) return 0xE340;
    if (strcmp(name, "image")   == 0) return 0xE2CA;
    if (strcmp(name, "user")    == 0) return 0xE4C4;
    if (strcmp(name, "family")  == 0) return 0xE68E;
    if (strcmp(name, "back")    == 0) return 0xE058;
    if (strcmp(name, "wrench")  == 0) return 0xE5D4;
    if (strcmp(name, "search")  == 0) return 0xE30C;
    if (strcmp(name, "tv")      == 0) return 0xE754;
    if (strcmp(name, "star")    == 0) return 0xE46A;
    if (strcmp(name, "lock")    == 0) return 0xE2FA;
    if (strcmp(name, "shield")  == 0) return 0xE40C;
    if (strcmp(name, "plus")    == 0) return 0xE3D4;
    if (strcmp(name, "close")   == 0) return 0xE4F6;
    if (strcmp(name, "pin")     == 0) return 0xE3E2;
    if (strcmp(name, "chat")    == 0) return 0xE168;
    if (strcmp(name, "list")    == 0) return 0xE2F0;
    if (strcmp(name, "help")    == 0) return 0xE3E8;
    if (strcmp(name, "alert")   == 0) return 0xE4E0;
    if (strcmp(name, "gift")    == 0) return 0xE276;
    if (strcmp(name, "sensor")  == 0) return 0xE9B2;
    if (strcmp(name, "pc")      == 0) return 0xE560;
    if (strcmp(name, "spark")   == 0) return 0xE6A2;
    if (strcmp(name, "ban")     == 0) return 0xE3DE;
    if (strcmp(name, "gear")    == 0) return 0xE272;
    if (strcmp(name, "sliders") == 0) return 0xE434;
    if (strcmp(name, "swap")    == 0) return 0xE094;
    if (strcmp(name, "folder")  == 0) return 0xE256;
    if (strcmp(name, "check")   == 0) return 0xE182;
    return 0xE464;
}

static uint32_t NextUtf8(const char** p) {
    const unsigned char* s = reinterpret_cast<const unsigned char*>(*p);
    if (!*s) return 0;
    uint32_t cp = '?';
    if (s[0] < 0x80u) {
        cp = s[0];
        *p += 1;
    } else if ((s[0] & 0xE0u) == 0xC0u && (s[1] & 0xC0u) == 0x80u) {
        cp = ((s[0] & 0x1Fu) << 6) | (s[1] & 0x3Fu);
        *p += 2;
    } else if ((s[0] & 0xF0u) == 0xE0u && (s[1] & 0xC0u) == 0x80u && (s[2] & 0xC0u) == 0x80u) {
        cp = ((s[0] & 0x0Fu) << 12) | ((s[1] & 0x3Fu) << 6) | (s[2] & 0x3Fu);
        *p += 3;
    } else if ((s[0] & 0xF8u) == 0xF0u && (s[1] & 0xC0u) == 0x80u && (s[2] & 0xC0u) == 0x80u && (s[3] & 0xC0u) == 0x80u) {
        cp = ((s[0] & 0x07u) << 18) | ((s[1] & 0x3Fu) << 12) | ((s[2] & 0x3Fu) << 6) | (s[3] & 0x3Fu);
        *p += 4;
    } else {
        *p += 1;
    }
    return cp;
}

static const AtlasGlyph* FindGlyph(const FontAtlas* atlas, uint32_t cp) {
    if (!atlas || !atlas->ready || !atlas->glyphs) return 0;
    for (int i = 0; i < atlas->glyph_count; ++i) {
        if (atlas->glyphs[i].codepoint == cp) return &atlas->glyphs[i];
    }
    return 0;
}

static uint8_t* ReadWholeFile(const char* path, size_t* out_size) {
    *out_size = 0;
    FILE* fp = fopen(path, "rb");
    if (!fp) return 0;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0 || sz > 4 * 1024 * 1024) {
        fclose(fp);
        return 0;
    }
    uint8_t* buf = static_cast<uint8_t*>(malloc(static_cast<size_t>(sz)));
    if (!buf) {
        fclose(fp);
        return 0;
    }
    size_t got = fread(buf, 1, static_cast<size_t>(sz), fp);
    fclose(fp);
    if (got != static_cast<size_t>(sz)) {
        free(buf);
        return 0;
    }
    *out_size = static_cast<size_t>(sz);
    return buf;
}

static bool BakeAtlas(FontAtlas* out, const char* ttf_path, float pixel_height, const uint32_t* cps, int cp_count) {
    memset(out, 0, sizeof(*out));
    size_t fsz = 0;
    uint8_t* ttf = ReadWholeFile(ttf_path, &fsz);
    if (!ttf) {
        EditorLog("Font file missing: %s", ttf_path);
        return false;
    }

    stbtt_fontinfo info;
    if (!stbtt_InitFont(&info, ttf, stbtt_GetFontOffsetForIndex(ttf, 0))) {
        EditorLog("stbtt_InitFont failed: %s", ttf_path);
        free(ttf);
        return false;
    }

    uint8_t* pixels = static_cast<uint8_t*>(calloc(kAtlasW * kAtlasH * 4, 1));
    AtlasGlyph* glyphs = static_cast<AtlasGlyph*>(calloc(static_cast<size_t>(cp_count), sizeof(AtlasGlyph)));
    if (!pixels || !glyphs) {
        free(pixels);
        free(glyphs);
        free(ttf);
        return false;
    }

    float scale = stbtt_ScaleForPixelHeight(&info, pixel_height);
    int asc = 0, desc = 0, gap = 0;
    stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
    out->base_px = pixel_height;
    out->ascent  = static_cast<float>(asc) * scale;
    out->descent = static_cast<float>(desc) * scale;

    int pen_x = 2, pen_y = 2, row_h = 0;
    int gcnt = 0;
    for (int i = 0; i < cp_count; ++i) {
        uint32_t cp = cps[i];
        int gidx = stbtt_FindGlyphIndex(&info, static_cast<int>(cp));
        if (gidx == 0 && cp != ' ') continue;

        int adv = 0, lsb = 0;
        stbtt_GetGlyphHMetrics(&info, gidx, &adv, &lsb);

        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        stbtt_GetGlyphBitmapBox(&info, gidx, scale, scale, &x0, &y0, &x1, &y1);
        int bw = x1 - x0;
        int bh = y1 - y0;

        if (pen_x + bw + 2 >= kAtlasW) {
            pen_x = 2;
            pen_y += row_h + 2;
            row_h = 0;
        }
        if (pen_y + bh + 2 >= kAtlasH) {
            EditorLog("Font atlas overflow at cp=0x%X in %s", cp, ttf_path);
            break;
        }

        if (bw > 0 && bh > 0) {
            uint8_t* mono = static_cast<uint8_t*>(malloc(static_cast<size_t>(bw * bh)));
            if (mono) {
                stbtt_MakeGlyphBitmap(&info, mono, bw, bh, bw, scale, scale, gidx);
                for (int y = 0; y < bh; ++y) {
                    uint8_t* dst = pixels + ((pen_y + y) * kAtlasW + pen_x) * 4;
                    const uint8_t* src = mono + y * bw;
                    for (int x = 0; x < bw; ++x) {
                        dst[x * 4 + 0] = 255;
                        dst[x * 4 + 1] = 255;
                        dst[x * 4 + 2] = 255;
                        dst[x * 4 + 3] = src[x];
                    }
                }
                free(mono);
            }
        }

        AtlasGlyph& g = glyphs[gcnt++];
        g.codepoint = cp;
        g.u0 = static_cast<float>(pen_x) / static_cast<float>(kAtlasW);
        g.v0 = static_cast<float>(pen_y) / static_cast<float>(kAtlasH);
        g.u1 = static_cast<float>(pen_x + bw) / static_cast<float>(kAtlasW);
        g.v1 = static_cast<float>(pen_y + bh) / static_cast<float>(kAtlasH);
        g.xoff = static_cast<float>(x0);
        g.yoff = static_cast<float>(y0);
        g.w = static_cast<float>(bw);
        g.h = static_cast<float>(bh);
        g.advance = static_cast<float>(adv) * scale;

        pen_x += bw + 2;
        if (bh > row_h) row_h = bh;
    }

    free(ttf);

    NTSTATUS st = xsdk_texture_create(&out->tex, XSDK_FORMAT_R8G8B8A8, kAtlasW, kAtlasH, 1, false);
    if (!NT_SUCCESS(st)) {
        EditorLog("xsdk_texture_create failed for %s: 0x%08X", ttf_path, static_cast<unsigned>(st));
        free(pixels);
        free(glyphs);
        return false;
    }
    xsdk_texture_upload(&out->tex, 0, pixels, kAtlasW * 4);
    xsdk_gpu_invalidate(out->tex.address, out->tex.size_bytes);
    free(pixels);

    out->glyphs = glyphs;
    out->glyph_count = gcnt;
    out->glyph_cap = cp_count;
    out->ready = true;
    EditorLog("Baked font atlas %s (%d glyphs, %.0fpx)", ttf_path, gcnt, pixel_height);
    return true;
}

static int BuildUiCodepoints(uint32_t* out, int cap) {
    int n = 0;
    for (uint32_t c = 0x20; c <= 0x7E && n < cap; ++c) out[n++] = c;
    static const uint32_t kExtras[] = {
        0x00A0, 0x00AE, 0x00B1, 0x00D7,
        0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026,
    };
    for (size_t i = 0; i < sizeof(kExtras) / sizeof(kExtras[0]) && n < cap; ++i) out[n++] = kExtras[i];
    for (uint32_t c = 0x0400; c <= 0x045F && n < cap; ++c) out[n++] = c;
    return n;
}

static float FontSizeForSlot(FontSlot f, bool* out_bold) {
    *out_bold = (f >= FONT_15B);
    switch (f) {
        case FONT_13:  return 13.0f;
        case FONT_15:  return 15.0f;
        case FONT_18:  return 18.0f;
        case FONT_21:  return 21.0f;
        case FONT_26:  return 26.0f;
        case FONT_32:  return 32.0f;
        case FONT_15B: return 15.0f;
        case FONT_18B: return 18.0f;
        case FONT_21B: return 21.0f;
        case FONT_26B: return 26.0f;
        case FONT_32B: return 32.0f;
        default:       return 16.0f;
    }
}

static float MeasureUtf8Width(const FontAtlas* atlas, const char* s, float scale) {
    float w = 0.0f;
    const char* p = s;
    while (uint32_t cp = NextUtf8(&p)) {
        const AtlasGlyph* g = FindGlyph(atlas, cp);
        if (!g) g = FindGlyph(atlas, '?');
        if (g) w += g->advance * scale;
    }
    return w;
}

}  // namespace

bool GfxContext::Init() {
    memset(this, 0, sizeof(*this));

    NTSTATUS st = xsdk_gpu_open();
    if (!NT_SUCCESS(st)) {
        EditorLog("xsdk_gpu_open failed: 0x%08X", static_cast<unsigned>(st));
        return false;
    }

    st = xsdk_shader_load(&vs, ui_vert.container, ui_vert.container_bytes);
    if (!NT_SUCCESS(st)) {
        EditorLog("xsdk_shader_load(vs) failed: 0x%08X", static_cast<unsigned>(st));
        return false;
    }
    st = xsdk_shader_load(&ps, ui_frag.container, ui_frag.container_bytes);
    if (!NT_SUCCESS(st)) {
        EditorLog("xsdk_shader_load(ps) failed: 0x%08X", static_cast<unsigned>(st));
        return false;
    }
    const uint32_t stride = kVertStrideBytes;
    st = xsdk_shader_set_vertex_layout(&vs, kUiLayout, 3, &stride);
    if (!NT_SUCCESS(st)) {
        EditorLog("xsdk_shader_set_vertex_layout failed: 0x%08X", static_cast<unsigned>(st));
        return false;
    }

    XsdkBlend blend_cfg;
    memset(&blend_cfg, 0, sizeof(blend_cfg));
    blend_cfg.color_source = XSDK_BLEND_SRC_ALPHA;
    blend_cfg.color_dest   = XSDK_BLEND_ONE_MINUS_SRC_ALPHA;
    blend_cfg.color_op     = XSDK_BLEND_OP_ADD;
    blend_cfg.alpha_source = XSDK_BLEND_ONE;
    blend_cfg.alpha_dest   = XSDK_BLEND_ONE_MINUS_SRC_ALPHA;
    blend_cfg.alpha_op     = XSDK_BLEND_OP_ADD;
    blend_cfg.write_mask   = XSDK_WRITE_ALL;
    xsdk_gpu_blend_state(&blend_alpha, &blend_cfg);

    XsdkSampler s_lin;
    memset(&s_lin, 0, sizeof(s_lin));
    s_lin.mag_filter = XSDK_FILTER_LINEAR;
    s_lin.min_filter = XSDK_FILTER_LINEAR;
    s_lin.mip_filter = XSDK_FILTER_POINT;
    s_lin.address_u  = XSDK_ADDRESS_CLAMP;
    s_lin.address_v  = XSDK_ADDRESS_CLAMP;
    s_lin.address_w  = XSDK_ADDRESS_CLAMP;
    xsdk_texture_sampler_state(&samp_linear, &s_lin);

    XsdkSampler s_pt = s_lin;
    s_pt.mag_filter = XSDK_FILTER_POINT;
    s_pt.min_filter = XSDK_FILTER_POINT;
    xsdk_texture_sampler_state(&samp_point, &s_pt);

    for (int i = 0; i < 2; ++i) {
        vbo[i] = xsdk_gpu_alloc(kVboBytes);
        if (!vbo[i]) {
            EditorLog("xsdk_gpu_alloc(vbo[%d]) failed", i);
            return false;
        }
        vbo_addr[i] = xsdk_gpu_address(vbo[i]);
        vbo_fence[i] = 0;
    }

    st = xsdk_texture_create(&white_tex, XSDK_FORMAT_R8G8B8A8, 1, 1, 1, false);
    if (!NT_SUCCESS(st)) {
        EditorLog("xsdk_texture_create(white_tex) failed: 0x%08X", static_cast<unsigned>(st));
        return false;
    }
    const uint32_t white_px = 0xFFFFFFFFu;
    xsdk_texture_upload(&white_tex, 0, &white_px, 4);
    xsdk_gpu_invalidate(white_tex.address, white_tex.size_bytes);

    uint32_t ui_cps[256];
    int ui_cp_count = BuildUiCodepoints(ui_cps, 256);
    BakeAtlas(&font_reg,  "game:/font.ttf",      24.0f, ui_cps, ui_cp_count);
    if (!BakeAtlas(&font_bold, "game:/font_bold.ttf", 24.0f, ui_cps, ui_cp_count)) {
        font_bold = font_reg;
    }
    icons_ready = BakeAtlas(&font_icons, "game:/icons.ttf", 64.0f,
                            kIconCodepoints, static_cast<int>(sizeof(kIconCodepoints) / sizeof(kIconCodepoints[0])));

    st = xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &fb_w, &fb_h);
    if (!NT_SUCCESS(st)) {
        EditorLog("xsdk_present_open failed: 0x%08X", static_cast<unsigned>(st));
        return false;
    }

    ready = true;
    EditorLog("GfxContext initialized (%ux%u 60fps xsdk Xenos GPU, icons=%d)", fb_w, fb_h, icons_ready ? 1 : 0);
    return true;
}

void GfxContext::Shutdown() {
    if (!ready) return;
    xsdk_gpu_wait(xsdk_gpu_fence(), 2000);
    InvalidateCoverCache();
    xsdk_present_close();
    if (vbo[0]) xsdk_gpu_free(vbo[0]);
    if (vbo[1]) xsdk_gpu_free(vbo[1]);
    xsdk_texture_free(&white_tex);
    if (font_reg.ready) {
        xsdk_texture_free(&font_reg.tex);
        free(font_reg.glyphs);
    }
    if (font_bold.ready && font_bold.glyphs != font_reg.glyphs) {
        xsdk_texture_free(&font_bold.tex);
        free(font_bold.glyphs);
    }
    if (font_icons.ready) {
        xsdk_texture_free(&font_icons.tex);
        free(font_icons.glyphs);
    }
    xsdk_shader_free(&ps);
    xsdk_shader_free(&vs);
    xsdk_gpu_close();
    ready = false;
}

void GfxContext::BeginFrame() {
    frame_idx = (frame_idx + 1) & 1;
    if (vbo_fence[frame_idx] != 0) {
        xsdk_gpu_wait(vbo_fence[frame_idx], 2000);
    }
    xsdk_present_begin(&fb_addr, 5000);

    xsdk_gpu_set_target(fb_w, fb_h);
    xsdk_gpu_set_blend(&blend_alpha);
    xsdk_gpu_set_shaders(&vs, &ps);
    xsdk_built_shader_set_literals(&ui_vert);
    xsdk_built_shader_set_literals(&ui_frag);

    vert_count  = 0;
    batch_start = 0;
    cur_tex     = &white_tex;
    cur_clamp   = true;
    xsdk_gpu_set_texture(UI_FRAG_SAMPLER_0_0, &white_tex, &samp_point);
}

void GfxContext::FlushBatch() {
    uint32_t count = vert_count - batch_start;
    if (count == 0) return;

    uint32_t byte_off = batch_start * kVertStrideBytes;
    uint32_t bytes    = count * kVertStrideBytes;
    uint32_t words    = bytes / 4;

    const uint32_t* src = reinterpret_cast<const uint32_t*>(g_staging_verts + batch_start * kVertFloats);
    volatile uint32_t* dst = vbo[frame_idx] + (byte_off / 4);
    for (uint32_t i = 0; i < words; ++i) {
        dst[i] = src[i];
    }
    xsdk_gpu_invalidate(vbo_addr[frame_idx] + byte_off, bytes);
    xsdk_gpu_set_vertices(0, vbo_addr[frame_idx] + byte_off, bytes);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, count);

    batch_start = vert_count;
}

void GfxContext::SetTexture(const XsdkTexture* tex, bool linear) {
    if (tex == cur_tex && linear == cur_clamp) return;
    FlushBatch();
    cur_tex = tex;
    cur_clamp = linear;
    xsdk_gpu_set_texture(UI_FRAG_SAMPLER_0_0, tex, linear ? &samp_linear : &samp_point);
}

void GfxContext::PushQuad(float x0, float y0, float x1, float y1,
                          float u0, float v0, float u1, float v1,
                          uint32_t c_top, uint32_t c_bot) {
    if (vert_count + 6 > kMaxVertsPerFrame) return;

    float nx0 = (x0 / 640.0f) - 1.0f;
    float nx1 = (x1 / 640.0f) - 1.0f;
    float ny0 = 1.0f - (y0 / 360.0f);
    float ny1 = 1.0f - (y1 / 360.0f);

    float tr = static_cast<float>((c_top >> 16) & 0xFFu) / 255.0f;
    float tg = static_cast<float>((c_top >> 8)  & 0xFFu) / 255.0f;
    float tb = static_cast<float>( c_top        & 0xFFu) / 255.0f;
    float ta = static_cast<float>((c_top >> 24) & 0xFFu) / 255.0f;

    float br = static_cast<float>((c_bot >> 16) & 0xFFu) / 255.0f;
    float bg = static_cast<float>((c_bot >> 8)  & 0xFFu) / 255.0f;
    float bb = static_cast<float>( c_bot        & 0xFFu) / 255.0f;
    float ba = static_cast<float>((c_bot >> 24) & 0xFFu) / 255.0f;

    float* v = g_staging_verts + vert_count * kVertFloats;
    // Tri 1: TL, TR, BR
    v[0]=nx0; v[1]=ny0; v[2]=u0; v[3]=v0; v[4]=tr; v[5]=tg; v[6]=tb; v[7]=ta; v += 8;
    v[0]=nx1; v[1]=ny0; v[2]=u1; v[3]=v0; v[4]=tr; v[5]=tg; v[6]=tb; v[7]=ta; v += 8;
    v[0]=nx1; v[1]=ny1; v[2]=u1; v[3]=v1; v[4]=br; v[5]=bg; v[6]=bb; v[7]=ba; v += 8;
    // Tri 2: TL, BR, BL
    v[0]=nx0; v[1]=ny0; v[2]=u0; v[3]=v0; v[4]=tr; v[5]=tg; v[6]=tb; v[7]=ta; v += 8;
    v[0]=nx1; v[1]=ny1; v[2]=u1; v[3]=v1; v[4]=br; v[5]=bg; v[6]=bb; v[7]=ba; v += 8;
    v[0]=nx0; v[1]=ny1; v[2]=u0; v[3]=v1; v[4]=br; v[5]=bg; v[6]=bb; v[7]=ba;
    vert_count += 6;
}

void GfxContext::EndFrame() {
    FlushBatch();
    xsdk_gpu_resolve(fb_addr, fb_w, fb_h, 0xFF34373Au);
    vbo_fence[frame_idx] = xsdk_gpu_fence();
    xsdk_present_end();
}

void GfxContext::Rect(float x, float y, float w, float h, uint32_t color) {
    if (w <= 0.0f || h <= 0.0f || ((color >> 24) & 0xFFu) == 0) return;
    SetTexture(&white_tex, false);
    PushQuad(x, y, x + w, y + h, 0.0f, 0.0f, 1.0f, 1.0f, color, color);
}

void GfxContext::RectOutline(float x, float y, float w, float h, float t, uint32_t color) {
    Rect(x, y, w, t, color);
    Rect(x, y + h - t, w, t, color);
    Rect(x, y, t, h, color);
    Rect(x + w - t, y, t, h, color);
}

void GfxContext::SoftShadow(float x, float y, float w, float h) {
    const float pads[5]   = { 14.0f, 10.0f, 7.0f, 4.0f, 2.0f };
    const unsigned alp[5] = { 16,    24,    32,   40,   48 };
    for (int i = 0; i < 5; ++i) {
        float p = pads[i];
        Rect(x - p * 0.45f, y + p * 0.65f, w + p * 0.9f, h + p * 0.55f, ARGB(alp[i], 0, 0, 0));
    }
}

void GfxContext::GradV(float x, float y, float w, float h, uint32_t top_col, uint32_t bot_col, int steps) {
    (void)steps;
    if (w <= 0.0f || h <= 0.0f) return;
    SetTexture(&white_tex, false);
    PushQuad(x, y, x + w, y + h, 0.0f, 0.0f, 1.0f, 1.0f, top_col, bot_col);
}

void GfxContext::TextUtf8(float x, float y, float w, float h, const char* utf8, FontSlot f, uint32_t color, TextAlign align, bool shadow) {
    if (!utf8 || !utf8[0] || ((color >> 24) & 0xFFu) == 0) return;
    bool bold = false;
    float px = FontSizeForSlot(f, &bold);
    const FontAtlas* atlas = bold ? &font_bold : &font_reg;
    if (!atlas->ready) return;

    float scale = px / atlas->base_px;
    float line_h = (atlas->ascent - atlas->descent) * scale;
    float tw = MeasureUtf8Width(atlas, utf8, scale);
    float draw_w = (w > 0.0f && tw > w) ? w : tw;

    float ox = x;
    if (align == ALIGN_CENTER) ox = x + (w - draw_w) * 0.5f;
    else if (align == ALIGN_RIGHT) ox = x + (w - draw_w);
    float base_y = y + (h - line_h) * 0.5f + atlas->ascent * scale;

    SetTexture(&atlas->tex, true);

    const int passes = shadow ? 2 : 1;
    uint32_t sh_col = ARGB(((color >> 24) & 0xFFu) * 2 / 3, 0, 0, 0);
    for (int pass = 0; pass < passes; ++pass) {
        float dx = (shadow && pass == 0) ? 1.0f : 0.0f;
        float dy = (shadow && pass == 0) ? 1.5f : 0.0f;
        uint32_t col = (shadow && pass == 0) ? sh_col : color;

        float cx = ox + dx;
        const char* p = utf8;
        while (uint32_t cp = NextUtf8(&p)) {
            const AtlasGlyph* g = FindGlyph(atlas, cp);
            if (!g) g = FindGlyph(atlas, '?');
            if (!g) continue;
            float adv = g->advance * scale;
            if (w > 0.0f && (cx - (ox + dx)) + adv > w + 1.0f) {
                const AtlasGlyph* el = FindGlyph(atlas, 0x2026);
                if (el && el->w > 0.0f) {
                    float gx0 = cx + el->xoff * scale;
                    float gy0 = base_y + dy + el->yoff * scale;
                    PushQuad(gx0, gy0, gx0 + el->w * scale, gy0 + el->h * scale,
                             el->u0, el->v0, el->u1, el->v1, col, col);
                }
                break;
            }
            if (g->w > 0.0f && g->h > 0.0f) {
                float gx0 = cx + g->xoff * scale;
                float gy0 = base_y + dy + g->yoff * scale;
                PushQuad(gx0, gy0, gx0 + g->w * scale, gy0 + g->h * scale,
                         g->u0, g->v0, g->u1, g->v1, col, col);
            }
            cx += adv;
        }
    }
}

void GfxContext::DrawIconCode(uint16_t cp, float cx, float cy, float size, uint32_t color, bool shadow) {
    if (!icons_ready || ((color >> 24) & 0xFFu) == 0) return;
    const AtlasGlyph* g = FindGlyph(&font_icons, cp);
    if (!g || g->w <= 0.0f || g->h <= 0.0f) return;

    float scale = size / font_icons.base_px;
    float dw = g->w * scale;
    float dh = g->h * scale;
    float x0 = cx - dw * 0.5f;
    float y0 = cy - dh * 0.5f;

    SetTexture(&font_icons.tex, true);
    if (shadow) {
        uint32_t sc = ARGB(((color >> 24) & 0xFFu) / 3, 0, 0, 0);
        PushQuad(x0 + 1.0f, y0 + 2.0f, x0 + 1.0f + dw, y0 + 2.0f + dh, g->u0, g->v0, g->u1, g->v1, sc, sc);
    }
    PushQuad(x0, y0, x0 + dw, y0 + dh, g->u0, g->v0, g->u1, g->v1, color, color);
}

void GfxContext::Glyph(const char* name, float cx, float cy, float sz, uint32_t fg, uint32_t bg_cut) {
    (void)bg_cut;
    if (icons_ready) {
        DrawIconCode(CodepointForGlyph(name), cx, cy, sz, fg, true);
        return;
    }
    float r = sz * 0.4f;
    RectOutline(cx - r, cy - r, r * 2.0f, r * 2.0f, 2.5f, fg);
}

void GfxContext::ButtonPill(float x, float y, const char* btn, const char* label, uint32_t pill_color, uint32_t text_color) {
    bool is_face = (strlen(btn) == 1 && (btn[0] == 'A' || btn[0] == 'B' || btn[0] == 'X' || btn[0] == 'Y'));
    if (is_face && icons_ready) {
        float cx = x + 15.0f;
        float cy = y + 15.0f;
        DrawIconCode(0xE18A, cx, cy, 26.0f, pill_color, true);
        TextUtf8(cx - 14.0f, y - 1.0f, 28.0f, 30.0f, btn, FONT_15B, ARGB(255, 255, 255, 255), ALIGN_CENTER, true);
        TextUtf8(x + 36.0f, y, 165.0f, 30.0f, label, FONT_15, text_color, ALIGN_LEFT, true);
    } else {
        float bw = (strlen(btn) <= 2) ? 36.0f : 62.0f;
        Rect(x, y + 4.0f, bw, 22.0f, ARGB(175, 42, 46, 52));
        RectOutline(x, y + 4.0f, bw, 22.0f, 1.0f, ARGB(190, 210, 216, 222));
        TextUtf8(x, y + 3.0f, bw, 23.0f, btn, FONT_13, ARGB(255, 255, 255, 255), ALIGN_CENTER, false);
        TextUtf8(x + bw + 7.0f, y, 165.0f, 30.0f, label, FONT_15, text_color, ALIGN_LEFT, true);
    }
}

void GfxContext::InvalidateCoverCache() {
    if (cover_loaded) {
        FlushBatch();
        xsdk_gpu_wait(xsdk_gpu_fence(), 2000);
        xsdk_texture_free(&cover_tex);
        cover_loaded = false;
    }
    cover_cache_uri[0] = '\0';
}

bool GfxContext::DrawCoverImage(const char* file_uri, float x, float y, float w, float h) {
    if (!file_uri || !file_uri[0] || w <= 0.0f || h <= 0.0f) return false;
    if (strcmp(cover_cache_uri, file_uri) != 0) {
        InvalidateCoverCache();

        const char* disk = file_uri;
        if (strncmp(disk, "file://", 7) == 0) disk += 7;

        int iw = 0, ih = 0, ic = 0;
        unsigned char* rgba = stbi_load(disk, &iw, &ih, &ic, 4);
        if (rgba && iw > 0 && ih > 0) {
            NTSTATUS st = xsdk_texture_create(&cover_tex, XSDK_FORMAT_R8G8B8A8,
                                              static_cast<uint32_t>(iw), static_cast<uint32_t>(ih), 1, false);
            if (NT_SUCCESS(st)) {
                xsdk_texture_upload(&cover_tex, 0, rgba, static_cast<uint32_t>(iw) * 4u);
                xsdk_gpu_invalidate(cover_tex.address, cover_tex.size_bytes);
                cover_loaded = true;
                EditorLog("Cover loaded: %s (%dx%d)", disk, iw, ih);
            } else {
                EditorLog("Cover texture create failed: %s (0x%08X)", disk, static_cast<unsigned>(st));
            }
            stbi_image_free(rgba);
        } else {
            EditorLog("Cover decode failed: %s", disk);
        }
        snprintf(cover_cache_uri, sizeof(cover_cache_uri), "%s", file_uri);
    }
    if (!cover_loaded) return false;

    SetTexture(&cover_tex, true);
    PushQuad(x, y, x + w, y + h, 0.0f, 0.0f, 1.0f, 1.0f, 0xFFFFFFFFu, 0xFFFFFFFFu);
    return true;
}
