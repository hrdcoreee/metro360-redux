#include "plugin_crt.h"

#include <xsdk/kernel.h>

static int ToLowerAscii(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A' + 'a';
    return c;
}

void* memcpy(void* dst, const void* src, size_t n) {
    unsigned char* d = (unsigned char*)dst;
    const unsigned char* s = (const unsigned char*)src;
    while (n--) *d++ = *s++;
    return dst;
}

void* memmove(void* dst, const void* src, size_t n) {
    unsigned char* d = (unsigned char*)dst;
    const unsigned char* s = (const unsigned char*)src;
    if (d == s || n == 0) return dst;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else {
        d += n;
        s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

void* memset(void* dst, int c, size_t n) {
    unsigned char* d = (unsigned char*)dst;
    unsigned char v = (unsigned char)c;
    while (n--) *d++ = v;
    return dst;
}

int memcmp(const void* a, const void* b, size_t n) {
    const unsigned char* pa = (const unsigned char*)a;
    const unsigned char* pb = (const unsigned char*)b;
    while (n--) {
        if (*pa != *pb) return (int)*pa - (int)*pb;
        pa++;
        pb++;
    }
    return 0;
}

size_t strlen(const char* s) {
    const char* p = s;
    while (*p) p++;
    return (size_t)(p - s);
}

int strcmp(const char* a, const char* b) {
    while (*a && *a == *b) { a++; b++; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int strncmp(const char* a, const char* b, size_t n) {
    while (n && *a && *a == *b) { a++; b++; n--; }
    if (n == 0) return 0;
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int PluginStricmp(const char* a, const char* b) {
    while (*a && *b) {
        int ca = ToLowerAscii((unsigned char)*a);
        int cb = ToLowerAscii((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return ToLowerAscii((unsigned char)*a) - ToLowerAscii((unsigned char)*b);
}

int PluginStrnicmp(const char* a, const char* b, size_t n) {
    while (n && *a && *b) {
        int ca = ToLowerAscii((unsigned char)*a);
        int cb = ToLowerAscii((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++; b++; n--;
    }
    if (n == 0) return 0;
    return ToLowerAscii((unsigned char)*a) - ToLowerAscii((unsigned char)*b);
}

char* strchr(const char* s, int c) {
    char ch = (char)c;
    while (*s) {
        if (*s == ch) return (char*)s;
        s++;
    }
    return (ch == '\0') ? (char*)s : (char*)0;
}

char* strrchr(const char* s, int c) {
    char ch = (char)c;
    const char* last = (const char*)0;
    while (*s) {
        if (*s == ch) last = s;
        s++;
    }
    if (ch == '\0') return (char*)s;
    return (char*)last;
}

char* strstr(const char* haystack, const char* needle) {
    if (!*needle) return (char*)haystack;
    for (const char* h = haystack; *h; h++) {
        const char* p = h;
        const char* n = needle;
        while (*p && *n && *p == *n) { p++; n++; }
        if (!*n) return (char*)h;
    }
    return (char*)0;
}

unsigned long strtoul(const char* nptr, char** endptr, int base) {
    const char* s = nptr;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    if (base == 0) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
        else if (s[0] == '0') { base = 8; s++; }
        else base = 10;
    } else if (base == 16 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
    }
    unsigned long val = 0;
    const char* start = s;
    while (*s) {
        int d = -1;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        if (d < 0 || d >= base) break;
        val = val * (unsigned long)base + (unsigned long)d;
        s++;
    }
    if (endptr) *endptr = (char*)(s == start ? nptr : s);
    return val;
}

int PluginSnprintf(char* buf, size_t cap, const char* fmt, ...) {
    if (!buf || cap == 0) return 0;
    va_list ap;
    va_start(ap, fmt);
    int32_t r = _vsnprintf(buf, (uint32_t)(cap - 1), fmt, ap);
    va_end(ap);
    buf[cap - 1] = '\0';
    return (r < 0) ? (int)(cap - 1) : (int)r;
}

size_t XWcsLen(const XWCHAR* s) {
    size_t n = 0;
    if (!s) return 0;
    while (s[n]) n++;
    return n;
}

void XWcsCpy(XWCHAR* dst, size_t cap, const XWCHAR* src) {
    if (!dst || cap == 0) return;
    size_t i = 0;
    if (src) {
        while (i + 1 < cap && src[i]) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = 0;
}

void XWcsCpyAscii(XWCHAR* dst, size_t cap, const char* ascii) {
    if (!dst || cap == 0) return;
    size_t i = 0;
    if (ascii) {
        while (i + 1 < cap && ascii[i]) {
            dst[i] = (XWCHAR)(unsigned char)ascii[i];
            i++;
        }
    }
    dst[i] = 0;
}

size_t Utf8ToUtf16(const char* utf8, XWCHAR* out, size_t out_cap) {
    if (!out || out_cap == 0) return 0;
    if (!utf8) { out[0] = 0; return 0; }
    size_t oi = 0;
    const unsigned char* p = (const unsigned char*)utf8;
    while (*p && oi + 1 < out_cap) {
        uint32_t cp = 0;
        if (*p < 0x80u) {
            cp = *p++;
        } else if ((*p & 0xE0u) == 0xC0u && (p[1] & 0xC0u) == 0x80u) {
            cp = ((uint32_t)(p[0] & 0x1Fu) << 6) | (uint32_t)(p[1] & 0x3Fu);
            p += 2;
        } else if ((*p & 0xF0u) == 0xE0u && (p[1] & 0xC0u) == 0x80u && (p[2] & 0xC0u) == 0x80u) {
            cp = ((uint32_t)(p[0] & 0x0Fu) << 12) | ((uint32_t)(p[1] & 0x3Fu) << 6) | (uint32_t)(p[2] & 0x3Fu);
            p += 3;
        } else if ((*p & 0xF8u) == 0xF0u && (p[1] & 0xC0u) == 0x80u && (p[2] & 0xC0u) == 0x80u && (p[3] & 0xC0u) == 0x80u) {
            cp = ((uint32_t)(p[0] & 0x07u) << 18) | ((uint32_t)(p[1] & 0x3Fu) << 12) |
                 ((uint32_t)(p[2] & 0x3Fu) << 6) | (uint32_t)(p[3] & 0x3Fu);
            p += 4;
        } else {
            p++;
            cp = '?';
        }
        if (cp <= 0xFFFFu) {
            out[oi++] = (XWCHAR)cp;
        } else if (oi + 2 < out_cap) {
            cp -= 0x10000u;
            out[oi++] = (XWCHAR)(0xD800u | (cp >> 10));
            out[oi++] = (XWCHAR)(0xDC00u | (cp & 0x3FFu));
        } else {
            break;
        }
    }
    out[oi] = 0;
    return oi;
}

size_t Utf16ToUtf8(const XWCHAR* utf16, size_t in_chars, char* out, size_t out_cap) {
    if (!out || out_cap == 0) return 0;
    if (!utf16) { out[0] = '\0'; return 0; }
    size_t oi = 0;
    for (size_t i = 0; i < in_chars && utf16[i] != 0; i++) {
        uint32_t cp = utf16[i];
        if (cp >= 0xD800u && cp <= 0xDBFFu && (i + 1) < in_chars) {
            uint32_t low = utf16[i + 1];
            if (low >= 0xDC00u && low <= 0xDFFFu) {
                cp = 0x10000u + (((cp - 0xD800u) << 10) | (low - 0xDC00u));
                i++;
            }
        }
        if (cp < 0x80u) {
            if (oi + 1 >= out_cap) break;
            out[oi++] = (char)cp;
        } else if (cp < 0x800u) {
            if (oi + 2 >= out_cap) break;
            out[oi++] = (char)(0xC0u | (cp >> 6));
            out[oi++] = (char)(0x80u | (cp & 0x3Fu));
        } else if (cp < 0x10000u) {
            if (oi + 3 >= out_cap) break;
            out[oi++] = (char)(0xE0u | (cp >> 12));
            out[oi++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
            out[oi++] = (char)(0x80u | (cp & 0x3Fu));
        } else {
            if (oi + 4 >= out_cap) break;
            out[oi++] = (char)(0xF0u | (cp >> 18));
            out[oi++] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
            out[oi++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
            out[oi++] = (char)(0x80u | (cp & 0x3Fu));
        }
    }
    out[oi] = '\0';
    return oi;
}

bool ParseNameAndUlong(const char* s, char* out_name, size_t name_cap, uint32_t* out_val) {
    if (!s || !out_name || name_cap == 0 || !out_val) return false;
    while (*s == ' ' || *s == '\t') s++;
    size_t i = 0;
    while (*s && *s != ' ' && *s != '\t' && i + 1 < name_cap) {
        out_name[i++] = *s++;
    }
    out_name[i] = '\0';
    if (i == 0) return false;
    while (*s == ' ' || *s == '\t') s++;
    if (*s < '0' || *s > '9') return false;
    char* end = (char*)0;
    unsigned long v = strtoul(s, &end, 10);
    if (end == s) return false;
    *out_val = (uint32_t)v;
    return true;
}

int ParseTwoTokens(const char* s, char* tok1, size_t cap1, char* tok2, size_t cap2) {
    if (tok1 && cap1 > 0) tok1[0] = '\0';
    if (tok2 && cap2 > 0) tok2[0] = '\0';
    if (!s) return 0;
    int count = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s && tok1 && cap1 > 0) {
        size_t i = 0;
        while (*s && *s != ' ' && *s != '\t' && i + 1 < cap1) tok1[i++] = *s++;
        tok1[i] = '\0';
        if (i > 0) count++;
    }
    while (*s == ' ' || *s == '\t') s++;
    if (*s && tok2 && cap2 > 0) {
        size_t i = 0;
        while (*s && *s != ' ' && *s != '\t' && i + 1 < cap2) tok2[i++] = *s++;
        tok2[i] = '\0';
        if (i > 0) count++;
    }
    return count;
}
