#include "gfx.h"
#include "kernel_mount.h"

#include <d3dx9math.h>
#include <math.h>
#include <string.h>

static void SetIdentityXForm(HXUIDC dc, float tx, float ty) {
    D3DXMATRIX m;
    D3DXMatrixIdentity(&m);
    m._41 = tx;
    m._42 = ty;
    XuiRenderSetTransform(dc, &m);
}

static WCHAR CodepointForGlyph(const char* name) {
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

bool GfxContext::Init() {
    memset(this, 0, sizeof(*this));

    d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d) {
        EditorLog("Direct3DCreate9 failed");
        return false;
    }

    ZeroMemory(&d3dpp, sizeof(d3dpp));
    d3dpp.BackBufferWidth        = 1280;
    d3dpp.BackBufferHeight       = 720;
    d3dpp.BackBufferFormat       = D3DFMT_A8R8G8B8;
    d3dpp.FrontBufferFormat      = D3DFMT_LE_X8R8G8B8;
    d3dpp.MultiSampleType        = D3DMULTISAMPLE_NONE;
    d3dpp.BackBufferCount        = 1;
    d3dpp.EnableAutoDepthStencil = TRUE;
    d3dpp.AutoDepthStencilFormat = D3DFMT_D24S8;
    d3dpp.SwapEffect             = D3DSWAPEFFECT_DISCARD;
    d3dpp.PresentationInterval   = D3DPRESENT_INTERVAL_ONE;

    HRESULT hr = d3d->CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3dpp, &device);
    if (FAILED(hr) || !device) {
        EditorLog("CreateDevice failed: 0x%08lX", static_cast<unsigned long>(hr));
        return false;
    }

    hr = XuiRenderInitShared(device, &d3dpp, XuiD3DXTextureLoader);
    if (FAILED(hr)) {
        EditorLog("XuiRenderInitShared failed: 0x%08lX", static_cast<unsigned long>(hr));
        return false;
    }

    hr = XuiRenderCreateDC(&dc);
    if (FAILED(hr)) {
        EditorLog("XuiRenderCreateDC failed: 0x%08lX", static_cast<unsigned long>(hr));
        return false;
    }

    XUIInitParams init_params;
    ZeroMemory(&init_params, sizeof(init_params));
    init_params.cbSize = sizeof(init_params);
    hr = XuiInit(&init_params);
    if (FAILED(hr)) {
        EditorLog("XuiInit failed: 0x%08lX", static_cast<unsigned long>(hr));
        return false;
    }

    hr = XuiCreateSolidBrush(0xFFFFFFFF, &white_brush);
    if (FAILED(hr)) {
        EditorLog("XuiCreateSolidBrush failed: 0x%08lX", static_cast<unsigned long>(hr));
        return false;
    }
    cover_brush = NULL;
    cover_w = 0;
    cover_h = 0;
    cover_cache_uri[0] = '\0';

    // Register SIL OFL OpenSans (full Cyrillic support!)
    TypefaceDescriptor desc;
    ZeroMemory(&desc, sizeof(desc));
    desc.szTypeface = L"OpenSans";
    desc.szLocator  = L"file://game:/font.ttf";
    hr = XuiRegisterTypeface(&desc, TRUE);
    EditorLog("XuiRegisterTypeface(OpenSans) -> 0x%08lX", static_cast<unsigned long>(hr));

    ZeroMemory(&desc, sizeof(desc));
    desc.szTypeface = L"OpenSansBold";
    desc.szLocator  = L"file://game:/font_bold.ttf";
    HRESULT hr_b = XuiRegisterTypeface(&desc, FALSE);
    EditorLog("XuiRegisterTypeface(OpenSansBold) -> 0x%08lX", static_cast<unsigned long>(hr_b));

    // Register MIT Phosphor-Fill crisp vector icon font
    ZeroMemory(&desc, sizeof(desc));
    desc.szTypeface = L"PhosphorFill";
    desc.szLocator  = L"file://game:/icons.ttf";
    HRESULT hr_ic = XuiRegisterTypeface(&desc, FALSE);
    EditorLog("XuiRegisterTypeface(PhosphorFill) -> 0x%08lX", static_cast<unsigned long>(hr_ic));
    icons_ready = SUCCEEDED(hr_ic);

    const float sizes[FONT_COUNT] = { 13, 15, 18, 21, 26, 32, 15, 18, 21, 26, 32 };
    for (int i = 0; i < FONT_COUNT; ++i) {
        LPCWSTR face = (i >= FONT_15B && SUCCEEDED(hr_b)) ? L"OpenSansBold" : L"OpenSans";
        XuiCreateFont(face, sizes[i], XUI_FONT_STYLE_NORMAL, 0, &fonts[i]);
    }

    const float icon_sizes[ICON_COUNT] = { 20, 26, 38, 52, 68, 84 };
    if (icons_ready) {
        for (int i = 0; i < ICON_COUNT; ++i) {
            XuiCreateFont(L"PhosphorFill", icon_sizes[i], XUI_FONT_STYLE_NORMAL, 0, &icon_fonts[i]);
        }
    }

    ready = true;
    EditorLog("GfxContext initialized (1280x720 60fps XuiRender + PhosphorFill=%d)", icons_ready ? 1 : 0);
    return true;
}

void GfxContext::BeginFrame() {
    device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, ARGB(255, 52, 55, 58), 1.0f, 0);
    XuiRenderBegin(dc, ARGB(0, 0, 0, 0));
    D3DXMATRIX view;
    D3DXMatrixIdentity(&view);
    XuiRenderSetViewTransform(dc, &view);
    XuiSetBlendMode(dc, XUI_BLEND_NORMAL);
}

void GfxContext::EndFrame() {
    XuiRenderEnd(dc);
    device->Present(NULL, NULL, NULL, NULL);
}

void GfxContext::Rect(float x, float y, float w, float h, DWORD color) {
    if (w <= 0.0f || h <= 0.0f || ((color >> 24) & 0xFF) == 0) return;
    SetIdentityXForm(dc, 0.0f, 0.0f);
    XuiSelectBrush(dc, white_brush);
    XuiSetColorFactor(dc, color);
    XUIRect r(x, y, x + w, y + h);
    XuiFillRect(dc, &r);
}

void GfxContext::RectOutline(float x, float y, float w, float h, float t, DWORD color) {
    Rect(x, y, w, t, color);
    Rect(x, y + h - t, w, t, color);
    Rect(x, y, t, h, color);
    Rect(x + w - t, y, t, h, color);
}

void GfxContext::SoftShadow(float x, float y, float w, float h) {
    // 5 nested soft layers matching Xbox 360 floating tile shadow depth
    const float pads[5]   = { 14.0f, 10.0f, 7.0f, 4.0f, 2.0f };
    const unsigned alp[5] = { 16,    24,    32,   40,   48 };
    for (int i = 0; i < 5; ++i) {
        float p = pads[i];
        Rect(x - p * 0.45f, y + p * 0.65f, w + p * 0.9f, h + p * 0.55f, ARGB(alp[i], 0, 0, 0));
    }
}

void GfxContext::GradV(float x, float y, float w, float h, DWORD top_col, DWORD bot_col, int steps) {
    if (steps < 2) steps = 2;
    float sh = h / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps - 1);
        Rect(x, y + sh * i, w, sh + 1.0f, LerpColor(top_col, bot_col, t));
    }
}

void GfxContext::TextUtf8(float x, float y, float w, float h, const char* utf8, FontSlot f, DWORD color, TextAlign align, bool shadow) {
    if (!utf8 || !utf8[0] || f < 0 || f >= FONT_COUNT || !fonts[f]) return;
    WCHAR wide[256];
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide, 255);
    if (n <= 1) return;
    wide[255] = 0;

    DWORD style = XUI_FONT_STYLE_SINGLE_LINE | XUI_FONT_STYLE_NO_WORDWRAP | XUI_FONT_STYLE_VERTICAL_CENTER | XUI_FONT_STYLE_ELLIPSIS;
    if (align == ALIGN_CENTER) style |= XUI_FONT_STYLE_CENTER_ALIGN;
    else if (align == ALIGN_RIGHT) style |= XUI_FONT_STYLE_RIGHT_ALIGN;

    XuiSelectFont(dc, fonts[f]);
    if (shadow) {
        SetIdentityXForm(dc, x + 1.0f, y + 1.5f);
        XuiSetColorFactor(dc, ARGB(((color >> 24) & 0xFF) * 2 / 3, 0, 0, 0));
        XUIRect sr(0.0f, 0.0f, w, h);
        XuiDrawText(dc, wide, style, 0, &sr);
    }
    SetIdentityXForm(dc, x, y);
    XuiSetColorFactor(dc, color);
    XUIRect r(0.0f, 0.0f, w, h);
    XuiDrawText(dc, wide, style, 0, &r);
}

void GfxContext::DrawIconCode(WCHAR cp, float cx, float cy, float size, DWORD color, bool shadow) {
    if (!icons_ready) return;
    IconSize bucket = ICON_52;
    float base_sz = 52.0f;
    if (size <= 23.0f)      { bucket = ICON_20; base_sz = 20.0f; }
    else if (size <= 32.0f) { bucket = ICON_26; base_sz = 26.0f; }
    else if (size <= 45.0f) { bucket = ICON_38; base_sz = 38.0f; }
    else if (size <= 60.0f) { bucket = ICON_52; base_sz = 52.0f; }
    else if (size <= 76.0f) { bucket = ICON_68; base_sz = 68.0f; }
    else                    { bucket = ICON_84; base_sz = 84.0f; }

    HXUIFONT font = icon_fonts[bucket];
    if (!font) return;

    WCHAR txt[2];
    txt[0] = cp;
    txt[1] = 0;

    float box = base_sz * 1.6f;
    DWORD style = XUI_FONT_STYLE_SINGLE_LINE | XUI_FONT_STYLE_NO_WORDWRAP | XUI_FONT_STYLE_CENTER_ALIGN | XUI_FONT_STYLE_VERTICAL_CENTER;

    XuiSelectFont(dc, font);
    if (shadow) {
        SetIdentityXForm(dc, cx - box * 0.5f + 1.0f, cy - box * 0.5f + 2.0f);
        XuiSetColorFactor(dc, ARGB(((color >> 24) & 0xFF) / 3, 0, 0, 0));
        XUIRect sr(0.0f, 0.0f, box, box);
        XuiDrawText(dc, txt, style, 0, &sr);
    }
    SetIdentityXForm(dc, cx - box * 0.5f, cy - box * 0.5f);
    XuiSetColorFactor(dc, color);
    XUIRect r(0.0f, 0.0f, box, box);
    XuiDrawText(dc, txt, style, 0, &r);
}

void GfxContext::Glyph(const char* name, float cx, float cy, float sz, DWORD fg, DWORD bg_cut) {
    (void)bg_cut;
    if (icons_ready) {
        DrawIconCode(CodepointForGlyph(name), cx, cy, sz, fg, true);
        return;
    }
    // Minimal fallback if icons.ttf were ever missing
    float r = sz * 0.4f;
    RectOutline(cx - r, cy - r, r * 2.0f, r * 2.0f, 2.5f, fg);
}

void GfxContext::ButtonPill(float x, float y, const char* btn, const char* label, DWORD pill_color, DWORD text_color) {
    bool is_face = (strlen(btn) == 1 && (btn[0] == 'A' || btn[0] == 'B' || btn[0] == 'X' || btn[0] == 'Y'));
    if (is_face && icons_ready) {
        // Authentic circular Xbox 360 face button using Phosphor filled circle (0xE18A)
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
    if (cover_brush) {
        XuiDestroyBrush(cover_brush);
        cover_brush = NULL;
    }
    cover_w = 0;
    cover_h = 0;
    cover_cache_uri[0] = '\0';
}

bool GfxContext::DrawCoverImage(const char* file_uri, float x, float y, float w, float h) {
    if (!file_uri || !file_uri[0] || w <= 0.0f || h <= 0.0f) return false;
    if (strcmp(cover_cache_uri, file_uri) != 0) {
        InvalidateCoverCache();
        WCHAR wuri[160];
        ZeroMemory(wuri, sizeof(wuri));
        size_t i = 0;
        for (; i + 1 < 160 && file_uri[i] != '\0'; ++i) {
            wuri[i] = static_cast<WCHAR>(static_cast<unsigned char>(file_uri[i]));
        }
        wuri[i] = 0;
        HXUIBRUSH br = NULL;
        HRESULT hr = XuiCreateTextureBrush(wuri, &br);
        if (SUCCEEDED(hr) && br) {
            cover_brush = br;
            UINT bw = 0, bh = 0;
            HRESULT hr_dim = XuiBrushGetDims(br, &bw, &bh);
            if (SUCCEEDED(hr_dim) && bw > 0 && bh > 0) {
                cover_w = bw;
                cover_h = bh;
            } else {
                cover_w = 438;
                cover_h = 600;
            }
            EditorLog("Cover loaded: %s (%ux%u, dim_hr=0x%08lX)", file_uri, cover_w, cover_h, static_cast<unsigned long>(hr_dim));
        } else {
            EditorLog("Cover load failed: %s (hr=0x%08lX)", file_uri, static_cast<unsigned long>(hr));
        }
        _snprintf(cover_cache_uri, sizeof(cover_cache_uri) - 1, "%s", file_uri);
        cover_cache_uri[sizeof(cover_cache_uri) - 1] = '\0';
    }
    if (!cover_brush || cover_w == 0 || cover_h == 0) return false;

    D3DXMATRIX xform;
    D3DXMatrixIdentity(&xform);
    xform._11 = w / static_cast<float>(cover_w);
    xform._22 = h / static_cast<float>(cover_h);
    xform._41 = x;
    xform._42 = y;
    XuiRenderSetTransform(dc, &xform);
    XuiSelectBrush(dc, cover_brush);
    XuiSetColorFactor(dc, 0xFFFFFFFF);
    XUIRect r(0.0f, 0.0f, static_cast<float>(cover_w), static_cast<float>(cover_h));
    XuiFillRect(dc, &r);
    return true;
}
