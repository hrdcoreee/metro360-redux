#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "kernel_ext.h"
#include "nt_io.h"

namespace metro360 {

static const uint32_t kDefaultAccentRgb = 0x107C10u;  // Classic Xbox Green
static const char* const kAccentConfigPath = "metro360:\\accent.txt";

// Live integer-only accent state (zero FPU/VMX in DPC/plugin context).
extern volatile uint32_t g_accent_rgb;
extern volatile int32_t  g_accent_enabled;
extern volatile int32_t  g_accent_target_h10;  // 0..3600 (tenths of a degree)
extern volatile int32_t  g_accent_s_scale10;   // Q10 (1024 = 1.0)
extern volatile int32_t  g_accent_v_scale10;   // Q10 (1024 = 1.0)

static inline int32_t AccentClampI(int32_t v, int32_t lo, int32_t hi) {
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

inline bool ParseHexRgb(const char* s, uint32_t* out_rgb) {
    if (!s || !out_rgb) return false;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == '#') ++s;

    uint32_t val = 0;
    for (int i = 0; i < 6; ++i) {
        int d = HexDigitVal(s[i]);
        if (d < 0) return false;
        val = (val << 4) | static_cast<uint32_t>(d);
    }
    const char tail = s[6];
    if (tail != '\0' && tail != '\r' && tail != '\n' && tail != ' ' && tail != '\t' && tail != '|') {
        return false;
    }
    *out_rgb = val & 0xFFFFFFu;
    return true;
}

inline void FormatHexRgb(uint32_t rgb, char out[7]) {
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

static inline void RgbToHsvInt(int32_t r, int32_t g, int32_t b, int32_t* out_h10, int32_t* out_s10, int32_t* out_v10) {
    int32_t cmax = r;
    if (g > cmax) cmax = g;
    if (b > cmax) cmax = b;
    int32_t cmin = r;
    if (g < cmin) cmin = g;
    if (b < cmin) cmin = b;
    int32_t delta = cmax - cmin;

    int32_t h10 = 0;
    if (delta > 0) {
        if (cmax == r) {
            h10 = (600 * (g - b)) / delta;
            if (h10 < 0) h10 += 3600;
        } else if (cmax == g) {
            h10 = 1200 + (600 * (b - r)) / delta;
        } else {
            h10 = 2400 + (600 * (r - g)) / delta;
        }
        while (h10 < 0) h10 += 3600;
        while (h10 >= 3600) h10 -= 3600;
    }
    *out_h10 = h10;
    *out_s10 = (cmax > 0) ? ((delta * 1024) / cmax) : 0;
    *out_v10 = (cmax * 1024) / 255;
}

static inline void HsvToRgbInt(int32_t h10, int32_t s10, int32_t v10, int32_t* out_r, int32_t* out_g, int32_t* out_b) {
    while (h10 < 0) h10 += 3600;
    while (h10 >= 3600) h10 -= 3600;
    int32_t c = (v10 * s10) >> 10;
    int32_t mod1200 = h10 % 1200;
    int32_t diff = mod1200 - 600;
    if (diff < 0) diff = -diff;
    int32_t x = (c * (600 - diff)) / 600;
    int32_t m = v10 - c;
    int32_t r = 0, g = 0, b = 0;
    if (h10 < 600)       { r = c; g = x; b = 0; }
    else if (h10 < 1200) { r = x; g = c; b = 0; }
    else if (h10 < 1800) { r = 0; g = c; b = x; }
    else if (h10 < 2400) { r = 0; g = x; b = c; }
    else if (h10 < 3000) { r = x; g = 0; b = c; }
    else                 { r = c; g = 0; b = x; }
    *out_r = AccentClampI(((r + m) * 255 + 512) >> 10, 0, 255);
    *out_g = AccentClampI(((g + m) * 255 + 512) >> 10, 0, 255);
    *out_b = AccentClampI(((b + m) * 255 + 512) >> 10, 0, 255);
}

inline void ApplyAccentRgbInMemory(uint32_t rgb) {
    rgb &= 0xFFFFFFu;
    if (rgb == kDefaultAccentRgb) {
        g_accent_enabled    = 0;
        g_accent_rgb        = kDefaultAccentRgb;
        g_accent_target_h10 = 1200;
        g_accent_s_scale10  = 1024;
        g_accent_v_scale10  = 1024;
        return;
    }

    int32_t r = static_cast<int32_t>((rgb >> 16) & 0xFFu);
    int32_t g = static_cast<int32_t>((rgb >> 8)  & 0xFFu);
    int32_t b = static_cast<int32_t>( rgb        & 0xFFu);
    int32_t th10 = 0, ts10 = 0, tv10 = 0;
    RgbToHsvInt(r, g, b, &th10, &ts10, &tv10);

    g_accent_target_h10 = th10;
    g_accent_s_scale10  = AccentClampI((ts10 * 1024) / 891, 0, 1178);    // /0.87, max 1.15
    g_accent_v_scale10  = AccentClampI((tv10 * 1024) / 532, 594, 1454);  // /0.52, [0.58..1.42]
    g_accent_rgb        = rgb;
    g_accent_enabled    = 1;
}

inline uint32_t GetAccentRgb() {
    return static_cast<uint32_t>(g_accent_rgb) & 0xFFFFFFu;
}

inline bool LoadAccentFromDisk(const char* path = kAccentConfigPath) {
    if (!path) return false;
    HANDLE h = NtOpenRead(path);
    if (!h) {
        ApplyAccentRgbInMemory(kDefaultAccentRgb);
        return false;
    }
    char buf[32];
    uint32_t got = 0;
    bool ok = false;
    if (NtReadBytes(h, buf, sizeof(buf) - 1, &got) && got >= 6) {
        buf[got] = '\0';
        uint32_t rgb = kDefaultAccentRgb;
        if (ParseHexRgb(buf, &rgb)) {
            ApplyAccentRgbInMemory(rgb);
            ok = true;
        }
    }
    NtClose(h);
    if (!ok) {
        ApplyAccentRgbInMemory(kDefaultAccentRgb);
    }
    return ok;
}

inline bool SaveAccentToDisk(uint32_t rgb, const char* path = kAccentConfigPath) {
    if (!path) return false;
    rgb &= 0xFFFFFFu;
    char hex[7];
    FormatHexRgb(rgb, hex);
    if (!NtWriteAtomic(path, hex, 6)) return false;
    ApplyAccentRgbInMemory(rgb);
    return true;
}

// Fast integer HSV hue-shift remap for Xbox Metro green -> user accent color.
// Preserves alpha and smoothly feathers hue edges [74..84] and [150..160].
inline uint32_t RemapAccentArgb(uint32_t argb) {
    if (!g_accent_enabled) return argb;

    const int32_t a = static_cast<int32_t>((argb >> 24) & 0xFFu);
    const int32_t r = static_cast<int32_t>((argb >> 16) & 0xFFu);
    const int32_t g = static_cast<int32_t>((argb >> 8)  & 0xFFu);
    const int32_t b = static_cast<int32_t>( argb        & 0xFFu);

    int32_t cmax = r;
    if (g > cmax) cmax = g;
    if (b > cmax) cmax = b;
    int32_t cmin = r;
    if (g < cmin) cmin = g;
    if (b < cmin) cmin = b;
    const int32_t delta = cmax - cmin;
    if (delta < 16 || cmax < 24 || delta * 4 < cmax || b >= g) {
        return argb;
    }

    int32_t h10 = 0;
    if (cmax == r) {
        h10 = (600 * (g - b)) / delta;
        if (h10 < 0) h10 += 3600;
    } else if (cmax == g) {
        h10 = 1200 + (600 * (b - r)) / delta;
    } else {
        h10 = 2400 + (600 * (r - g)) / delta;
    }

    if (h10 < 740 || h10 > 1600) {
        return argb;
    }

    int32_t w = 100;
    if (h10 < 840) {
        w = h10 - 740;
    } else if (h10 > 1500) {
        w = 1600 - h10;
    }

    const int32_t s10 = (delta * 1024) / cmax;
    const int32_t v10 = (cmax * 1024) / 255;

    int32_t new_h10 = g_accent_target_h10 + ((h10 - 1180) * 35) / 100;
    int32_t new_s10 = AccentClampI((s10 * g_accent_s_scale10) >> 10, 0, 1024);
    int32_t new_v10 = AccentClampI((v10 * g_accent_v_scale10) >> 10, 0, 1024);

    int32_t nr = 0, ng = 0, nb = 0;
    HsvToRgbInt(new_h10, new_s10, new_v10, &nr, &ng, &nb);

    int32_t out_r = (r * (100 - w) + nr * w + 50) / 100;
    int32_t out_g = (g * (100 - w) + ng * w + 50) / 100;
    int32_t out_b = (b * (100 - w) + nb * w + 50) / 100;
    out_r = AccentClampI(out_r, 0, 255);
    out_g = AccentClampI(out_g, 0, 255);
    out_b = AccentClampI(out_b, 0, 255);

    return (static_cast<uint32_t>(a) << 24) |
           (static_cast<uint32_t>(out_r) << 16) |
           (static_cast<uint32_t>(out_g) << 8) |
            static_cast<uint32_t>(out_b);
}

static inline bool AccentStartsWithW(const XWCHAR* s, const XWCHAR* prefix) {
    if (!s || !prefix) return false;
    while (*prefix) {
        XWCHAR a = *s++;
        XWCHAR b = *prefix++;
        if (a >= u'A' && a <= u'Z') a = static_cast<XWCHAR>(a - u'A' + u'a');
        if (b >= u'A' && b <= u'Z') b = static_cast<XWCHAR>(b - u'A' + u'a');
        if (a != b) return false;
    }
    return true;
}

static inline bool AccentContainsW(const XWCHAR* haystack, const XWCHAR* needle) {
    if (!haystack || !needle) return false;
    const size_t nlen = XWcsLen(needle);
    for (const XWCHAR* p = haystack; *p; ++p) {
        size_t i = 0;
        for (; i < nlen && p[i]; ++i) {
            XWCHAR a = p[i];
            XWCHAR b = needle[i];
            if (a >= u'A' && a <= u'Z') a = static_cast<XWCHAR>(a - u'A' + u'a');
            if (b >= u'A' && b <= u'Z') b = static_cast<XWCHAR>(b - u'A' + u'a');
            if (a != b) break;
        }
        if (i == nlen) return true;
    }
    return false;
}

// Strictly allow only built-in system UI PNGs — never tint game covers, gamerpics, avatars, or user previews.
inline bool IsSystemUiPngUri(const XWCHAR* uri) {
    if (!uri || !MmIsAddressValid(const_cast<XWCHAR*>(uri))) return false;
    const bool is_sys =
        AccentStartsWithW(uri, reinterpret_cast<const XWCHAR*>(u"common://")) ||
        AccentStartsWithW(uri, reinterpret_cast<const XWCHAR*>(u"section://")) ||
        AccentStartsWithW(uri, reinterpret_cast<const XWCHAR*>(u"memory://")) ||
        AccentStartsWithW(uri, reinterpret_cast<const XWCHAR*>(u"file://flash:"));
    if (!is_sys) return false;

    if (AccentContainsW(uri, reinterpret_cast<const XWCHAR*>(u"avatar")) ||
        AccentContainsW(uri, reinterpret_cast<const XWCHAR*>(u"gamerpic")) ||
        AccentContainsW(uri, reinterpret_cast<const XWCHAR*>(u"boxart")) ||
        AccentContainsW(uri, reinterpret_cast<const XWCHAR*>(u"previews/")) ||
        AccentContainsW(uri, reinterpret_cast<const XWCHAR*>(u"http:")) ||
        AccentContainsW(uri, reinterpret_cast<const XWCHAR*>(u"https:")) ||
        AccentContainsW(uri, reinterpret_cast<const XWCHAR*>(u"epix:")) ||
        AccentContainsW(uri, reinterpret_cast<const XWCHAR*>(u"metro360:"))) {
        return false;
    }
    return true;
}

struct MetroLockedRect {
    int32_t Pitch;
    void*   pBits;
};

typedef int32_t (*IxuiLockTextureRectFn)(void* dev, void* tex, uint32_t level, MetroLockedRect* lr, const void* rect, uint32_t flags);
typedef int32_t (*IxuiUnlockTextureRectFn)(void* dev, void* tex, uint32_t level);

// Recolors a decoded linear A8R8G8B8 system UI texture using verified retail 17559
// IXuiDevice COM vtable slots (0x88 = LockTextureRect, 0x8C = UnlockTextureRect).
inline void RecolorLinearPngTexture(void* xui_device, void* d3d_tex, uint32_t w, uint32_t h) {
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
    lr.pBits = 0;
    int32_t hr = lock_fn(xui_device, d3d_tex, 0, &lr, 0, 0);
    if (hr >= 0 && lr.pBits && MmIsAddressValid(lr.pBits) &&
        lr.Pitch >= static_cast<int32_t>(w * 4) && lr.Pitch <= static_cast<int32_t>(w * 8 + 512)) {
        uint8_t* base = static_cast<uint8_t*>(lr.pBits);
        for (uint32_t y = 0; y < h; ++y) {
            uint32_t* row = reinterpret_cast<uint32_t*>(base + y * static_cast<uint32_t>(lr.Pitch));
            for (uint32_t x = 0; x < w; ++x) {
                row[x] = RemapAccentArgb(row[x]);
            }
        }
        unlock_fn(xui_device, d3d_tex, 0);
    }
}

}  // namespace metro360
