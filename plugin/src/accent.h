#pragma once

#include <xtl.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <math.h>

namespace metro360 {

static const ULONG kDefaultAccentRgb = 0x107C10u;  // Classic Xbox Green
static const char* kAccentConfigPath = "metro360:\\accent.txt";

// Live accent state shared across dash.xex, xam.xex, and sync server threads.
// Defined once in main.cpp so all translation units share the exact same state.
extern volatile ULONG g_accent_rgb;
extern volatile LONG  g_accent_enabled;
extern volatile float g_accent_target_h;
extern volatile float g_accent_s_scale;
extern volatile float g_accent_v_scale;

static inline float AccentClampF(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline int HexDigitVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

inline bool ParseHexRgb(const char* s, ULONG* out_rgb) {
    if (!s || !out_rgb) return false;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == '#') ++s;

    ULONG val = 0;
    for (int i = 0; i < 6; ++i) {
        int d = HexDigitVal(s[i]);
        if (d < 0) return false;
        val = (val << 4) | static_cast<ULONG>(d);
    }
    const char tail = s[6];
    if (tail != '\0' && tail != '\r' && tail != '\n' && tail != ' ' && tail != '\t' && tail != '|') {
        return false;
    }
    *out_rgb = val & 0xFFFFFFu;
    return true;
}

inline void FormatHexRgb(ULONG rgb, char out[7]) {
    static const char kHex[] = "0123456789ABCDEF";
    rgb &= 0xFFFFFFu;
    out[0] = kHex[(rgb >> 20) & 0xF];
    out[1] = kHex[(rgb >> 16) & 0xF];
    out[2] = kHex[(rgb >> 12) & 0xF];
    out[3] = kHex[(rgb >> 8)  & 0xF];
    out[4] = kHex[(rgb >> 4)  & 0xF];
    out[5] = kHex[ rgb        & 0xF];
    out[6] = '\0';
}

static inline void RgbToHsv(float r, float g, float b, float* out_h, float* out_s, float* out_v) {
    float cmax = r;
    if (g > cmax) cmax = g;
    if (b > cmax) cmax = b;
    float cmin = r;
    if (g < cmin) cmin = g;
    if (b < cmin) cmin = b;
    float delta = cmax - cmin;

    float h = 0.0f;
    if (delta > 0.0001f) {
        if (cmax == r) {
            h = 60.0f * fmodf((g - b) / delta, 6.0f);
            if (h < 0.0f) h += 360.0f;
        } else if (cmax == g) {
            h = 60.0f * (((b - r) / delta) + 2.0f);
        } else {
            h = 60.0f * (((r - g) / delta) + 4.0f);
        }
    }
    *out_h = h;
    *out_s = (cmax > 0.0001f) ? (delta / cmax) : 0.0f;
    *out_v = cmax;
}

static inline void HsvToRgb(float h, float s, float v, float* out_r, float* out_g, float* out_b) {
    while (h < 0.0f) h += 360.0f;
    while (h >= 360.0f) h -= 360.0f;
    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    float m = v - c;
    float r = 0.0f, g = 0.0f, b = 0.0f;
    if (h < 60.0f)       { r = c; g = x; b = 0; }
    else if (h < 120.0f) { r = x; g = c; b = 0; }
    else if (h < 180.0f) { r = 0; g = c; b = x; }
    else if (h < 240.0f) { r = 0; g = x; b = c; }
    else if (h < 300.0f) { r = x; g = 0; b = c; }
    else                 { r = c; g = 0; b = x; }
    *out_r = r + m;
    *out_g = g + m;
    *out_b = b + m;
}

inline void ApplyAccentRgbInMemory(ULONG rgb) {
    rgb &= 0xFFFFFFu;
    if (rgb == kDefaultAccentRgb) {
        g_accent_enabled = 0;
        g_accent_rgb = kDefaultAccentRgb;
        g_accent_target_h = 120.0f;
        g_accent_s_scale = 1.0f;
        g_accent_v_scale = 1.0f;
        return;
    }

    float r = static_cast<float>((rgb >> 16) & 0xFF) / 255.0f;
    float g = static_cast<float>((rgb >> 8)  & 0xFF) / 255.0f;
    float b = static_cast<float>( rgb        & 0xFF) / 255.0f;
    float th = 0.0f, ts = 0.0f, tv = 0.0f;
    RgbToHsv(r, g, b, &th, &ts, &tv);

    g_accent_target_h = th;
    g_accent_s_scale  = AccentClampF(ts / 0.87f, 0.0f, 1.15f);
    g_accent_v_scale  = AccentClampF(tv / 0.52f, 0.58f, 1.42f);
    g_accent_rgb      = rgb;
    g_accent_enabled  = 1;
}

inline ULONG GetAccentRgb() {
    return static_cast<ULONG>(g_accent_rgb) & 0xFFFFFFu;
}

inline bool LoadAccentFromDisk(const char* path = kAccentConfigPath) {
    if (!path) return false;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        ApplyAccentRgbInMemory(kDefaultAccentRgb);
        return false;
    }
    char buf[32];
    DWORD got = 0;
    bool ok = false;
    if (ReadFile(h, buf, sizeof(buf) - 1, &got, NULL) && got >= 6) {
        buf[got] = '\0';
        ULONG rgb = kDefaultAccentRgb;
        if (ParseHexRgb(buf, &rgb)) {
            ApplyAccentRgbInMemory(rgb);
            ok = true;
        }
    }
    CloseHandle(h);
    if (!ok) {
        ApplyAccentRgbInMemory(kDefaultAccentRgb);
    }
    return ok;
}

inline bool SaveAccentToDisk(ULONG rgb, const char* path = kAccentConfigPath) {
    if (!path) return false;
    rgb &= 0xFFFFFFu;
    char hex[7];
    FormatHexRgb(rgb, hex);

    char tmp_path[180];
    _snprintf(tmp_path, sizeof(tmp_path) - 1, "%s.tmp", path);
    tmp_path[sizeof(tmp_path) - 1] = '\0';

    HANDLE h = CreateFileA(tmp_path, GENERIC_WRITE, 0, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;

    DWORD wrote = 0;
    bool ok = WriteFile(h, hex, 6, &wrote, NULL) && (wrote == 6);
    if (ok) FlushFileBuffers(h);
    CloseHandle(h);

    if (!ok) {
        DeleteFileA(tmp_path);
        return false;
    }
    DeleteFileA(path);
    if (!MoveFileA(tmp_path, path)) {
        DeleteFileA(tmp_path);
        return false;
    }
    ApplyAccentRgbInMemory(rgb);
    return true;
}

// Fast HSV hue-shift remap for Xbox Metro green -> user accent color.
// Preserves original alpha and smoothly feathers hue edges [74..84] and [150..160].
inline DWORD RemapAccentArgb(DWORD argb) {
    if (!g_accent_enabled) return argb;

    const int a = static_cast<int>((argb >> 24) & 0xFFu);
    const int r = static_cast<int>((argb >> 16) & 0xFFu);
    const int g = static_cast<int>((argb >> 8)  & 0xFFu);
    const int b = static_cast<int>( argb        & 0xFFu);

    // Fast integer reject: skips neutral grays, white, black, red, blue, purple, etc.
    int cmax = r;
    if (g > cmax) cmax = g;
    if (b > cmax) cmax = b;
    int cmin = r;
    if (g < cmin) cmin = g;
    if (b < cmin) cmin = b;
    const int delta = cmax - cmin;
    if (delta < 16 || cmax < 24 || delta * 4 < cmax || b >= g) {
        return argb;
    }

    float h = 0.0f;
    if (cmax == r) {
        h = 60.0f * fmodf(static_cast<float>(g - b) / static_cast<float>(delta), 6.0f);
        if (h < 0.0f) h += 360.0f;
    } else if (cmax == g) {
        h = 60.0f * ((static_cast<float>(b - r) / static_cast<float>(delta)) + 2.0f);
    } else {
        h = 60.0f * ((static_cast<float>(r - g) / static_cast<float>(delta)) + 4.0f);
    }

    if (h < 74.0f || h > 160.0f) {
        return argb;
    }

    float w = 1.0f;
    if (h < 84.0f) {
        w = (h - 74.0f) * 0.1f;
    } else if (h > 150.0f) {
        w = (160.0f - h) * 0.1f;
    }

    const float s = static_cast<float>(delta) / static_cast<float>(cmax);
    const float v = static_cast<float>(cmax) / 255.0f;

    float new_h = g_accent_target_h + (h - 118.0f) * 0.35f;
    float new_s = AccentClampF(s * g_accent_s_scale, 0.0f, 1.0f);
    float new_v = AccentClampF(v * g_accent_v_scale, 0.0f, 1.0f);

    float nr = 0.0f, ng = 0.0f, nb = 0.0f;
    HsvToRgb(new_h, new_s, new_v, &nr, &ng, &nb);

    const float fr = static_cast<float>(r) / 255.0f;
    const float fg = static_cast<float>(g) / 255.0f;
    const float fb = static_cast<float>(b) / 255.0f;

    int out_r = static_cast<int>((fr + (nr - fr) * w) * 255.0f + 0.5f);
    int out_g = static_cast<int>((fg + (ng - fg) * w) * 255.0f + 0.5f);
    int out_b = static_cast<int>((fb + (nb - fb) * w) * 255.0f + 0.5f);
    if (out_r < 0) out_r = 0; else if (out_r > 255) out_r = 255;
    if (out_g < 0) out_g = 0; else if (out_g > 255) out_g = 255;
    if (out_b < 0) out_b = 0; else if (out_b > 255) out_b = 255;

    return (static_cast<DWORD>(a) << 24) |
           (static_cast<DWORD>(out_r) << 16) |
           (static_cast<DWORD>(out_g) << 8) |
            static_cast<DWORD>(out_b);
}

static inline bool AccentStartsWithW(LPCWSTR s, LPCWSTR prefix) {
    if (!s || !prefix) return false;
    while (*prefix) {
        wchar_t a = *s++;
        wchar_t b = *prefix++;
        if (a >= L'A' && a <= L'Z') a = static_cast<wchar_t>(a - L'A' + L'a');
        if (b >= L'A' && b <= L'Z') b = static_cast<wchar_t>(b - L'A' + L'a');
        if (a != b) return false;
    }
    return true;
}

static inline bool AccentContainsW(LPCWSTR haystack, LPCWSTR needle) {
    if (!haystack || !needle) return false;
    const size_t nlen = wcslen(needle);
    for (LPCWSTR p = haystack; *p; ++p) {
        size_t i = 0;
        for (; i < nlen && p[i]; ++i) {
            wchar_t a = p[i];
            wchar_t b = needle[i];
            if (a >= L'A' && a <= L'Z') a = static_cast<wchar_t>(a - L'A' + L'a');
            if (b >= L'A' && b <= L'Z') b = static_cast<wchar_t>(b - L'A' + L'a');
            if (a != b) break;
        }
        if (i == nlen) return true;
    }
    return false;
}

// Strictly allow only built-in system UI PNGs — never tint game covers, gamerpics, avatars, or user previews.
inline bool IsSystemUiPngUri(LPCWSTR uri) {
    if (!uri || !MmIsAddressValid(const_cast<LPWSTR>(uri))) return false;
    const bool is_sys =
        AccentStartsWithW(uri, L"common://") ||
        AccentStartsWithW(uri, L"section://") ||
        AccentStartsWithW(uri, L"memory://") ||
        AccentStartsWithW(uri, L"file://flash:");
    if (!is_sys) return false;

    if (AccentContainsW(uri, L"avatar") ||
        AccentContainsW(uri, L"gamerpic") ||
        AccentContainsW(uri, L"boxart") ||
        AccentContainsW(uri, L"previews/") ||
        AccentContainsW(uri, L"http:") ||
        AccentContainsW(uri, L"https:") ||
        AccentContainsW(uri, L"epix:") ||
        AccentContainsW(uri, L"metro360:")) {
        return false;
    }
    return true;
}

struct MetroLockedRect {
    INT   Pitch;
    void* pBits;
};

typedef LONG (*IxuiLockTextureRectFn)(void* dev, void* tex, UINT level, MetroLockedRect* lr, const RECT* rect, DWORD flags);
typedef LONG (*IxuiUnlockTextureRectFn)(void* dev, void* tex, UINT level);

// Recolors a decoded linear A8R8G8B8 system UI texture using verified retail 17559
// IXuiDevice COM vtable slots (0x88 = LockTextureRect, 0x8C = UnlockTextureRect).
inline void RecolorLinearPngTexture(void* xui_device, void* d3d_tex, UINT w, UINT h) {
    if (!g_accent_enabled) return;
    if (!xui_device || !d3d_tex || w == 0 || w > 1280 || h == 0 || h > 720) return;
    if (!MmIsAddressValid(xui_device)) return;

    void** vtbl = *reinterpret_cast<void***>(xui_device);
    if (!vtbl || !MmIsAddressValid(vtbl) || !MmIsAddressValid(vtbl + 35)) return;

    IxuiLockTextureRectFn   lock_fn   = reinterpret_cast<IxuiLockTextureRectFn>(vtbl[0x88 / 4]);
    IxuiUnlockTextureRectFn unlock_fn = reinterpret_cast<IxuiUnlockTextureRectFn>(vtbl[0x8C / 4]);
    if (!lock_fn || !unlock_fn) return;

    MetroLockedRect lr;
    lr.Pitch = 0;
    lr.pBits = NULL;
    LONG hr = lock_fn(xui_device, d3d_tex, 0, &lr, NULL, 0);
    if (hr >= 0 && lr.pBits && MmIsAddressValid(lr.pBits) &&
        lr.Pitch >= static_cast<INT>(w * 4) && lr.Pitch <= static_cast<INT>(w * 8 + 512)) {
        BYTE* base = static_cast<BYTE*>(lr.pBits);
        for (UINT y = 0; y < h; ++y) {
            DWORD* row = reinterpret_cast<DWORD*>(base + y * static_cast<UINT>(lr.Pitch));
            for (UINT x = 0; x < w; ++x) {
                row[x] = RemapAccentArgb(row[x]);
            }
        }
        unlock_fn(xui_device, d3d_tex, 0);
    }
}

}  // namespace metro360
