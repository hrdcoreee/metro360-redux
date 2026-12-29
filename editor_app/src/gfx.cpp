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

    const float sizes[FONT_COUNT] = { 13, 15, 18, 21, 26, 32, 15, 18, 21, 26, 32 };
    for (int i = 0; i < FONT_COUNT; ++i) {
        LPCWSTR face = (i >= FONT_15B && SUCCEEDED(hr_b)) ? L"OpenSansBold" : L"OpenSans";
        XuiCreateFont(face, sizes[i], XUI_FONT_STYLE_NORMAL, 0, &fonts[i]);
    }

    ready = true;
    EditorLog("GfxContext initialized (1280x720 60fps XuiRender)");
    return true;
}

void GfxContext::BeginFrame() {
    device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, ARGB(255, 22, 26, 30), 1.0f, 0);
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

void GfxContext::Glyph(const char* name, float cx, float cy, float sz, DWORD fg, DWORD bg_cut) {
    float r = sz * 0.5f;
    if (strcmp(name, "disc") == 0) {
        Rect(cx - r * 0.8f, cy - r * 0.8f, r * 1.6f, r * 1.6f, fg);
        Rect(cx - r * 0.35f, cy - r * 0.95f, r * 0.7f, r * 1.9f, fg);
        Rect(cx - r * 0.95f, cy - r * 0.35f, r * 1.9f, r * 0.7f, fg);
        Rect(cx - r * 0.32f, cy - r * 0.32f, r * 0.64f, r * 0.64f, bg_cut);
    } else if (strcmp(name, "gamepad") == 0) {
        Rect(cx - r * 0.95f, cy - r * 0.45f, r * 1.9f, r * 0.85f, fg);
        Rect(cx - r * 0.95f, cy + r * 0.1f, r * 0.55f, r * 0.45f, fg);
        Rect(cx + r * 0.4f, cy + r * 0.1f, r * 0.55f, r * 0.45f, fg);
        Rect(cx - r * 0.55f, cy - r * 0.12f, r * 0.25f, r * 0.25f, bg_cut);
        Rect(cx + r * 0.35f, cy - r * 0.22f, r * 0.22f, r * 0.22f, bg_cut);
        Rect(cx + r * 0.16f, cy + r * 0.02f, r * 0.22f, r * 0.22f, bg_cut);
    } else if (strcmp(name, "bag") == 0) {
        Rect(cx - r * 0.75f, cy - r * 0.38f, r * 1.5f, r * 1.25f, fg);
        RectOutline(cx - r * 0.38f, cy - r * 0.85f, r * 0.76f, r * 0.55f, (r * 0.16f > 2.0f) ? r * 0.16f : 2.0f, fg);
    } else if (strcmp(name, "clock") == 0) {
        float t = (r * 0.18f > 2.5f) ? r * 0.18f : 2.5f;
        RectOutline(cx - r * 0.85f, cy - r * 0.85f, r * 1.7f, r * 1.7f, t, fg);
        Rect(cx - t * 0.5f, cy - r * 0.52f, t, r * 0.6f, fg);
        Rect(cx, cy - t * 0.5f, r * 0.45f, t, fg);
    } else if (strcmp(name, "grid") == 0) {
        float g = r * 0.22f;
        float s = r * 0.78f;
        Rect(cx - s - g * 0.5f, cy - s - g * 0.5f, s, s, fg);
        Rect(cx + g * 0.5f, cy - s - g * 0.5f, s, s, fg);
        Rect(cx - s - g * 0.5f, cy + g * 0.5f, s, s, fg);
        Rect(cx + g * 0.5f, cy + g * 0.5f, s, s, fg);
    } else if (strcmp(name, "console") == 0) {
        Rect(cx - r * 0.48f, cy - r * 0.92f, r * 0.96f, r * 1.84f, fg);
        Rect(cx - r * 0.18f, cy - r * 0.36f, r * 0.36f, r * 0.36f, bg_cut);
    } else if (strcmp(name, "hdd") == 0) {
        float t = (r * 0.18f > 2.5f) ? r * 0.18f : 2.5f;
        RectOutline(cx - r * 0.92f, cy - r * 0.55f, r * 1.84f, r * 1.1f, t, fg);
        Rect(cx - r * 0.6f, cy + r * 0.08f, r * 0.75f, t, fg);
        Rect(cx + r * 0.38f, cy - r * 0.05f, r * 0.28f, r * 0.28f, fg);
    } else if (strcmp(name, "power") == 0) {
        float t = (r * 0.2f > 2.5f) ? r * 0.2f : 2.5f;
        RectOutline(cx - r * 0.78f, cy - r * 0.68f, r * 1.56f, r * 1.56f, t, fg);
        Rect(cx - r * 0.28f, cy - r * 0.78f, r * 0.56f, r * 0.48f, bg_cut);
        Rect(cx - t * 0.55f, cy - r * 0.95f, t * 1.1f, r * 0.92f, fg);
    } else if (strcmp(name, "layout") == 0) {
        Rect(cx - r * 0.9f, cy - r * 0.8f, r * 0.78f, r * 1.6f, fg);
        Rect(cx + r * 0.06f, cy - r * 0.8f, r * 0.84f, r * 0.72f, fg);
        Rect(cx + r * 0.06f, cy + r * 0.08f, r * 0.84f, r * 0.72f, fg);
    } else if (strcmp(name, "edit") == 0) {
        Rect(cx - r * 0.8f, cy + r * 0.55f, r * 1.6f, r * 0.28f, fg);
        Rect(cx - r * 0.55f, cy - r * 0.1f, r * 1.1f, r * 0.45f, fg);
        Rect(cx - r * 0.15f, cy - r * 0.65f, r * 0.7f, r * 0.55f, fg);
    } else if (strcmp(name, "wifi") == 0) {
        Rect(cx - r * 0.85f, cy - r * 0.65f, r * 1.7f, r * 0.24f, fg);
        Rect(cx - r * 0.55f, cy - r * 0.18f, r * 1.1f, r * 0.24f, fg);
        Rect(cx - r * 0.22f, cy + r * 0.28f, r * 0.44f, r * 0.44f, fg);
    } else if (strcmp(name, "video") == 0 || strcmp(name, "play") == 0) {
        Rect(cx - r * 0.85f, cy - r * 0.55f, r * 1.25f, r * 1.1f, fg);
        Rect(cx + r * 0.5f, cy - r * 0.35f, r * 0.38f, r * 0.7f, fg);
    } else if (strcmp(name, "music") == 0) {
        Rect(cx - r * 0.7f, cy + r * 0.25f, r * 0.55f, r * 0.52f, fg);
        Rect(cx - r * 0.28f, cy - r * 0.8f, r * 0.18f, r * 1.25f, fg);
        Rect(cx - r * 0.28f, cy - r * 0.8f, r * 0.9f, r * 0.26f, fg);
        Rect(cx + r * 0.44f, cy - r * 0.65f, r * 0.18f, r * 1.15f, fg);
        Rect(cx + r * 0.08f, cy + r * 0.1f, r * 0.54f, r * 0.52f, fg);
    } else if (strcmp(name, "gear") == 0 || strcmp(name, "sliders") == 0 || strcmp(name, "wrench") == 0) {
        Rect(cx - r * 0.72f, cy - r * 0.72f, r * 1.44f, r * 1.44f, fg);
        Rect(cx - r * 0.95f, cy - r * 0.24f, r * 1.9f, r * 0.48f, fg);
        Rect(cx - r * 0.24f, cy - r * 0.95f, r * 0.48f, r * 1.9f, fg);
        Rect(cx - r * 0.32f, cy - r * 0.32f, r * 0.64f, r * 0.64f, bg_cut);
    } else if (strcmp(name, "back") == 0) {
        Rect(cx - r * 0.85f, cy - r * 0.15f, r * 1.7f, r * 0.3f, fg);
        Rect(cx - r * 0.85f, cy - r * 0.55f, r * 0.32f, r * 1.1f, fg);
    } else {
        RectOutline(cx - r * 0.75f, cy - r * 0.75f, r * 1.5f, r * 1.5f, (r * 0.2f > 2.5f) ? r * 0.2f : 2.5f, fg);
        Rect(cx - r * 0.25f, cy - r * 0.25f, r * 0.5f, r * 0.5f, fg);
    }
}

void GfxContext::ButtonPill(float x, float y, const char* btn, const char* label, DWORD pill_color, DWORD text_color) {
    float bw = (strlen(btn) <= 1) ? 26.0f : (strlen(btn) == 2 ? 38.0f : 62.0f);
    Rect(x, y + 3.0f, bw, 24.0f, pill_color);
    TextUtf8(x, y + 2.0f, bw, 25.0f, btn, FONT_15B, ARGB(255, 16, 20, 16), ALIGN_CENTER, false);
    TextUtf8(x + bw + 7.0f, y, 165.0f, 30.0f, label, FONT_15, text_color, ALIGN_LEFT, true);
}
