#pragma once

// metro360-redux - In-RAM library store for direct stock dash.xex injection
// into native gameslibrary: and applibrary: (no custom/fake Epix pages).
//
// Strictly C++98 / VS2010 XDK compatible.

#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "kernel_ext.h"

namespace metro360 {

enum {
    kMaxLibraryItems       = 192,
    kMaxLibraryJsonBytes   = 262144,
    kContentTypeGod        = 0x00007000u,
    kContentTypeXbla       = 0x000D0000u,
    // In dash.xex (sub_928AB198), 0x00090000/0x000C0000 is Video (PackageType & 4);
    // real Apps (PackageType & 2) are 0x00007000 with dwCategory != 0!
    kContentTypeApp        = 0x00007000u,
    kAppCategoryApps       = 0x00000008u,
};

struct LibraryItem {
    char  id[48];
    bool  is_app;
    bool  is_stfs;
    DWORD orig_tid;
    DWORD effective_tid;
    char  marker[42];       // "M360_%03d_%08lX" for non-STFS entries
    char  title_utf8[128];
    WCHAR title_w[64];      // Native UTF-16BE on Xbox 360 PPC
    char  launch[240];
    char  cover_file[64];
    char  icon_path[96];
};

extern CRITICAL_SECTION g_lib_cs;
extern volatile LONG    g_lib_cs_state;   // 0=uninit, 1=initing, 2=ready
extern volatile LONG    g_lib_loaded;
extern volatile LONG    g_lib_dirty;
extern LibraryItem      g_lib_items[kMaxLibraryItems];
extern int              g_lib_count;

inline void InitLibraryInject() {
    for (;;) {
        LONG cur = InterlockedCompareExchange(&g_lib_cs_state, 1, 0);
        if (cur == 0) {
            InitializeCriticalSection(&g_lib_cs);
            InterlockedExchange(&g_lib_cs_state, 2);
            return;
        }
        if (cur == 2) {
            return;
        }
        Sleep(1);
    }
}

inline void MarkLibraryDirty() {
    InterlockedExchange(&g_lib_dirty, 1);
}

inline void LibStrCopy(char* dst, size_t cap, const char* src) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    _snprintf(dst, cap - 1, "%s", src);
    dst[cap - 1] = '\0';
}

inline void LibWcsCopyAscii(WCHAR* dst, size_t cap, const char* ascii) {
    if (!dst || cap == 0) return;
    size_t i = 0;
    if (ascii) {
        for (; i + 1 < cap && ascii[i] != '\0'; ++i) {
            dst[i] = static_cast<WCHAR>(static_cast<unsigned char>(ascii[i]));
        }
    }
    dst[i] = 0;
}

inline void LibWcsCopySafe(WCHAR* dst, size_t cap, const WCHAR* src) {
    if (!dst || cap == 0) return;
    size_t i = 0;
    if (src) {
        for (; i + 1 < cap && src[i] != 0; ++i) {
            dst[i] = src[i];
        }
    }
    dst[i] = 0;
}

inline bool LibStartsWithI(const char* s, const char* prefix) {
    if (!s || !prefix) return false;
    return _strnicmp(s, prefix, strlen(prefix)) == 0;
}

inline bool LibIsMarker(const char* szFileName) {
    if (!szFileName || !MmIsAddressValid(const_cast<char*>(szFileName))) return false;
    return strncmp(szFileName, "M360_", 5) == 0;
}

inline bool LibIsSafeCoverName(const char* name) {
    if (!name) return false;
    const size_t len = strlen(name);
    if (len < 5 || len > 63) return false;
    if (_stricmp(name + len - 4, ".jpg") != 0) return false;
    if (strstr(name, "..") != NULL) return false;
    for (size_t i = 0; i < len; ++i) {
        const char c = name[i];
        const bool ok =
            (c >= 'A' && c <= 'Z') ||
            (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
            c == '.' || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

inline bool LibParseHexU32(const char* s, size_t n, DWORD* out_val) {
    if (!s || n != 8 || !out_val) return false;
    DWORD v = 0;
    for (size_t i = 0; i < 8; ++i) {
        char c = s[i];
        DWORD d = 0;
        if (c >= '0' && c <= '9') d = static_cast<DWORD>(c - '0');
        else if (c >= 'A' && c <= 'F') d = static_cast<DWORD>(c - 'A' + 10);
        else if (c >= 'a' && c <= 'f') d = static_cast<DWORD>(c - 'a' + 10);
        else return false;
        v = (v << 4) | d;
    }
    *out_val = v;
    return true;
}

inline DWORD LibFnv1a16(const char* s) {
    DWORD h = 2166136261u;
    if (s) {
        for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p; ++p) {
            unsigned char c = *p;
            if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c - 'A' + 'a');
            h ^= static_cast<DWORD>(c);
            h *= 16777619u;
        }
    }
    return ((h >> 16) ^ (h & 0xFFFFu)) & 0xFFFFu;
}

inline bool LibFileExists(const char* path) {
    if (!path || path[0] == '\0') return false;
    return GetFileAttributesA(path) != static_cast<DWORD>(-1);
}

inline bool LibCoverExists(const char* cover_file) {
    if (!LibIsSafeCoverName(cover_file)) return false;
    char full[128];
    _snprintf(full, sizeof(full) - 1, "metro360:\\covers\\%s", cover_file);
    full[sizeof(full) - 1] = '\0';
    return LibFileExists(full);
}

inline const char* JsonSkipWs(const char* p) {
    while (p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
    return p;
}

inline int LibHexDigitVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

inline bool JsonParseHex4(const char* p, unsigned int* out_u) {
    if (!p || !out_u) return false;
    unsigned int v = 0;
    for (int i = 0; i < 4; ++i) {
        int d = LibHexDigitVal(p[i]);
        if (d < 0) return false;
        v = (v << 4) | static_cast<unsigned int>(d);
    }
    *out_u = v;
    return true;
}

inline void AppendUtf8(unsigned int cp, char* out, size_t cap, size_t* io_pos) {
    size_t pos = *io_pos;
    if (cp <= 0x7Fu) {
        if (pos + 1 < cap) out[pos++] = static_cast<char>(cp);
    } else if (cp <= 0x7FFu) {
        if (pos + 2 < cap) {
            out[pos++] = static_cast<char>(0xC0u | (cp >> 6));
            out[pos++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        }
    } else if (cp <= 0xFFFFu) {
        if (pos + 3 < cap) {
            out[pos++] = static_cast<char>(0xE0u | (cp >> 12));
            out[pos++] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out[pos++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        }
    } else if (cp <= 0x10FFFFu) {
        if (pos + 4 < cap) {
            out[pos++] = static_cast<char>(0xF0u | (cp >> 18));
            out[pos++] = static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
            out[pos++] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out[pos++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        }
    }
    *io_pos = pos;
}

inline const char* JsonReadString(const char* p, char* out, size_t cap) {
    if (out && cap > 0) out[0] = '\0';
    p = JsonSkipWs(p);
    if (!p || *p != '"') return NULL;
    ++p;
    size_t pos = 0;
    while (*p && *p != '"') {
        if (*p == '\\' && p[1] != '\0') {
            ++p;
            char c = *p++;
            if (c == '"' || c == '\\' || c == '/') {
                if (out && pos + 1 < cap) out[pos++] = c;
            } else if (c == 'n') {
                if (out && pos + 1 < cap) out[pos++] = ' ';
            } else if (c == 'r' || c == 't' || c == 'b' || c == 'f') {
                if (out && pos + 1 < cap) out[pos++] = ' ';
            } else if (c == 'u') {
                unsigned int u = 0;
                if (JsonParseHex4(p, &u)) {
                    p += 4;
                    if (u >= 0xD800u && u <= 0xDBFFu && p[0] == '\\' && p[1] == 'u') {
                        unsigned int u2 = 0;
                        if (JsonParseHex4(p + 2, &u2) && u2 >= 0xDC00u && u2 <= 0xDFFFu) {
                            p += 6;
                            unsigned int cp = 0x10000u + (((u - 0xD800u) << 10) | (u2 - 0xDC00u));
                            if (out) AppendUtf8(cp, out, cap, &pos);
                            continue;
                        }
                    }
                    if (out) AppendUtf8(u, out, cap, &pos);
                }
            }
        } else {
            if (out && pos + 1 < cap) out[pos++] = *p;
            ++p;
        }
    }
    if (out && cap > 0) out[pos] = '\0';
    if (*p == '"') ++p;
    return p;
}

inline const char* JsonSkipValue(const char* p) {
    p = JsonSkipWs(p);
    if (!p || *p == '\0') return NULL;
    if (*p == '"') {
        return JsonReadString(p, NULL, 0);
    }
    if (*p == '{' || *p == '[') {
        char open_c = *p;
        char close_c = (open_c == '{') ? '}' : ']';
        int depth = 1;
        ++p;
        while (*p && depth > 0) {
            if (*p == '"') {
                p = JsonReadString(p, NULL, 0);
                if (!p) return NULL;
                continue;
            }
            if (*p == open_c) ++depth;
            else if (*p == close_c) --depth;
            ++p;
        }
        return p;
    }
    while (*p && *p != ',' && *p != '}' && *p != ']' &&
           *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
        ++p;
    }
    return p;
}

inline const char* JsonFindTopKey(const char* json, const char* key) {
    const char* p = JsonSkipWs(json);
    if (!p || *p != '{') return NULL;
    ++p;
    char kbuf[64];
    while (*p) {
        p = JsonSkipWs(p);
        if (*p == '}') break;
        if (*p == ',') { ++p; continue; }
        if (*p != '"') break;
        p = JsonReadString(p, kbuf, sizeof(kbuf));
        if (!p) break;
        p = JsonSkipWs(p);
        if (*p != ':') break;
        p = JsonSkipWs(p + 1);
        if (_stricmp(kbuf, key) == 0) {
            return p;
        }
        p = JsonSkipValue(p);
        if (!p) break;
    }
    return NULL;
}

inline bool LibIsTidUsed(const LibraryItem* items, int count, DWORD tid) {
    for (int i = 0; i < count; ++i) {
        if (items[i].effective_tid == tid) return true;
    }
    return false;
}

inline void ParseLibrarySection(const char* arr_start, bool default_is_app, LibraryItem* out_items, int* io_count) {
    const char* p = JsonSkipWs(arr_start);
    if (!p || *p != '[') return;
    ++p;

    while (*p && *io_count < kMaxLibraryItems) {
        p = JsonSkipWs(p);
        if (*p == ']') break;
        if (*p == ',') { ++p; continue; }
        if (*p != '{') break;
        ++p;

        LibraryItem it;
        ZeroMemory(&it, sizeof(it));
        it.is_app = default_is_app;
        char tid_str[32];
        tid_str[0] = '\0';
        char kind_str[16];
        kind_str[0] = '\0';

        char key[48];
        char val[256];
        while (*p) {
            p = JsonSkipWs(p);
            if (*p == '}') { ++p; break; }
            if (*p == ',') { ++p; continue; }
            if (*p != '"') break;
            p = JsonReadString(p, key, sizeof(key));
            if (!p) break;
            p = JsonSkipWs(p);
            if (*p != ':') break;
            p = JsonSkipWs(p + 1);

            if (*p == '"') {
                p = JsonReadString(p, val, sizeof(val));
                if (!p) break;
                if (_stricmp(key, "id") == 0) LibStrCopy(it.id, sizeof(it.id), val);
                else if (_stricmp(key, "kind") == 0) LibStrCopy(kind_str, sizeof(kind_str), val);
                else if (_stricmp(key, "title") == 0) LibStrCopy(it.title_utf8, sizeof(it.title_utf8), val);
                else if (_stricmp(key, "launchPath") == 0 || _stricmp(key, "launch") == 0) LibStrCopy(it.launch, sizeof(it.launch), val);
                else if (_stricmp(key, "titleId") == 0) LibStrCopy(tid_str, sizeof(tid_str), val);
                else if (_stricmp(key, "coverFile") == 0) LibStrCopy(it.cover_file, sizeof(it.cover_file), val);
                else if (_stricmp(key, "iconPath") == 0 || _stricmp(key, "icon") == 0) LibStrCopy(it.icon_path, sizeof(it.icon_path), val);
            } else {
                p = JsonSkipValue(p);
                if (!p) break;
            }
        }

        if (kind_str[0] != '\0') {
            it.is_app = (_stricmp(kind_str, "app") == 0);
        }
        if (it.launch[0] == '\0' && it.title_utf8[0] == '\0') {
            continue;
        }
        it.is_stfs = LibStartsWithI(it.launch, "@stfs:");

        DWORD parsed_tid = 0;
        if (strlen(tid_str) == 8 && LibParseHexU32(tid_str, 8, &parsed_tid)) {
            it.orig_tid = parsed_tid;
        }

        // Convert UTF-8 display name to native Xbox 360 UTF-16BE WCHAR.
        const char* disp = it.title_utf8[0] ? it.title_utf8 : it.id;
        MultiByteToWideChar(CP_UTF8, 0, disp, -1, it.title_w, 63);
        it.title_w[63] = 0;

        // Cover fallback: if coverFile missing or invalid, check metro360:\covers\<ORIG_TID>.jpg
        if (!LibCoverExists(it.cover_file) && it.orig_tid != 0) {
            char cand[24];
            _snprintf(cand, sizeof(cand) - 1, "%08lX.jpg", static_cast<unsigned long>(it.orig_tid));
            cand[sizeof(cand) - 1] = '\0';
            if (LibCoverExists(cand)) {
                LibStrCopy(it.cover_file, sizeof(it.cover_file), cand);
            } else {
                it.cover_file[0] = '\0';
            }
        }

        // Assign deterministic unique TitleID + marker for injected (.xex) entries.
        const int idx = *io_count;
        DWORD eff = it.orig_tid;
        if (!it.is_stfs) {
            if (eff == 0 || eff == 0xFFFF0000u || eff == 0xFFFFFFFFu || LibIsTidUsed(out_items, idx, eff)) {
                eff = 0x4D330000u | LibFnv1a16(it.launch);
                while (LibIsTidUsed(out_items, idx, eff)) {
                    eff = 0x4D330000u | ((eff + 1u) & 0xFFFFu);
                }
            }
            it.effective_tid = eff;
            _snprintf(it.marker, sizeof(it.marker) - 1, "M360_%03d_%08lX",
                      idx, static_cast<unsigned long>(eff));
            it.marker[sizeof(it.marker) - 1] = '\0';
        } else {
            it.effective_tid = eff;
            it.marker[0] = '\0';
        }

        out_items[(*io_count)++] = it;
    }
}

// Loads metro360:\library.json into g_lib_items.
// Returns total count loaded (-1 on malloc failure).
inline int LoadLibraryFromDisk(bool force = false) {
    InitLibraryInject();
    if (!force && g_lib_loaded && !g_lib_dirty) {
        return g_lib_count;
    }

    HANDLE h = CreateFileA("metro360:\\library.json", GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        EnterCriticalSection(&g_lib_cs);
        g_lib_count = 0;
        LeaveCriticalSection(&g_lib_cs);
        InterlockedExchange(&g_lib_dirty, 0);
        InterlockedExchange(&g_lib_loaded, 1);
        return 0;
    }

    const DWORD sz = GetFileSize(h, NULL);
    if (sz == 0 || sz == static_cast<DWORD>(-1) || sz > kMaxLibraryJsonBytes) {
        CloseHandle(h);
        EnterCriticalSection(&g_lib_cs);
        g_lib_count = 0;
        LeaveCriticalSection(&g_lib_cs);
        InterlockedExchange(&g_lib_dirty, 0);
        InterlockedExchange(&g_lib_loaded, 1);
        return 0;
    }

    char* buf = static_cast<char*>(SysAlloc(sz + 1));
    if (!buf) {
        CloseHandle(h);
        return -1;
    }
    DWORD got = 0;
    BOOL ok = ReadFile(h, buf, sz, &got, NULL);
    CloseHandle(h);
    if (!ok || got == 0) {
        SysFree(buf);
        return 0;
    }
    buf[got] = '\0';

    LibraryItem* temp = static_cast<LibraryItem*>(SysAlloc(sizeof(LibraryItem) * kMaxLibraryItems));
    if (!temp) {
        SysFree(buf);
        return -1;
    }
    int cnt = 0;
    const char* games_arr = JsonFindTopKey(buf, "games");
    if (games_arr) ParseLibrarySection(games_arr, false, temp, &cnt);
    const char* apps_arr = JsonFindTopKey(buf, "apps");
    if (apps_arr) ParseLibrarySection(apps_arr, true, temp, &cnt);
    const char* items_arr = JsonFindTopKey(buf, "items");
    if (items_arr && cnt == 0) ParseLibrarySection(items_arr, false, temp, &cnt);

    EnterCriticalSection(&g_lib_cs);
    memcpy(g_lib_items, temp, sizeof(LibraryItem) * cnt);
    g_lib_count = cnt;
    LeaveCriticalSection(&g_lib_cs);

    SysFree(temp);
    SysFree(buf);
    InterlockedExchange(&g_lib_dirty, 0);
    InterlockedExchange(&g_lib_loaded, 1);
    return cnt;
}

inline void BuildCoverUri(const char* cover_file, WCHAR out_uri[260]) {
    const wchar_t* prefix = L"file://metro360:/covers/";
    size_t pos = 0;
    while (prefix[pos] != 0 && pos + 1 < 260) {
        out_uri[pos] = prefix[pos];
        ++pos;
    }
    for (size_t i = 0; cover_file[i] != '\0' && pos + 1 < 260; ++i) {
        out_uri[pos++] = static_cast<WCHAR>(static_cast<unsigned char>(cover_file[i]));
    }
    out_uri[pos] = 0;
}

inline bool ResolveCoverUriForTitle(DWORD tid, const char* marker_or_null, WCHAR out_uri[260]) {
    if (!out_uri) return false;
    out_uri[0] = 0;
    if (!g_lib_cs_state) return false;
    if (g_lib_cs_state != 2) InitLibraryInject();

    char found_file[64];
    found_file[0] = '\0';

    const bool is_m = LibIsMarker(marker_or_null);
    EnterCriticalSection(&g_lib_cs);
    if (is_m) {
        for (int i = 0; i < g_lib_count; ++i) {
            if (!g_lib_items[i].is_stfs && _stricmp(g_lib_items[i].marker, marker_or_null) == 0) {
                if (g_lib_items[i].cover_file[0] != '\0') {
                    LibStrCopy(found_file, sizeof(found_file), g_lib_items[i].cover_file);
                }
                break;
            }
        }
    }
    if (found_file[0] == '\0' && tid != 0) {
        for (int i = 0; i < g_lib_count; ++i) {
            if (g_lib_items[i].cover_file[0] == '\0') continue;
            if (g_lib_items[i].effective_tid == tid || g_lib_items[i].orig_tid == tid) {
                LibStrCopy(found_file, sizeof(found_file), g_lib_items[i].cover_file);
                break;
            }
        }
    }
    LeaveCriticalSection(&g_lib_cs);

    if (found_file[0] != '\0' && LibCoverExists(found_file)) {
        BuildCoverUri(found_file, out_uri);
        return true;
    }

    // Direct disk fallback: metro360:\covers\<TITLEID>.jpg (works for any real GOD/XBLA game too!)
    if (tid != 0) {
        char cand[24];
        _snprintf(cand, sizeof(cand) - 1, "%08lX.jpg", static_cast<unsigned long>(tid));
        cand[sizeof(cand) - 1] = '\0';
        if (LibCoverExists(cand)) {
            BuildCoverUri(cand, out_uri);
            return true;
        }
        _snprintf(cand, sizeof(cand) - 1, "%08lx.jpg", static_cast<unsigned long>(tid));
        cand[sizeof(cand) - 1] = '\0';
        if (LibCoverExists(cand)) {
            BuildCoverUri(cand, out_uri);
            return true;
        }
    }

    return false;
}

inline bool ResolveCoverUriFromBoxartUrl(LPCWSTR uri, WCHAR out_uri[260]) {
    if (!uri || !out_uri) return false;
    out_uri[0] = 0;

    // Narrow ASCII copy (boxart URLs are pure ASCII).
    char s[300];
    size_t len = 0;
    for (; len + 1 < sizeof(s) && uri[len] != 0; ++len) {
        WCHAR ch = uri[len];
        if (ch >= 0x80) return false;
        s[len] = static_cast<char>(ch);
    }
    s[len] = '\0';

    // Only intercept known Xbox boxart filenames.
    const bool is_boxart =
        strstr(s, "boxartlg.jpg") != NULL ||
        strstr(s, "boxartsm.jpg") != NULL ||
        strstr(s, "largeboxart.jpg") != NULL ||
        strstr(s, "smallboxart.jpg") != NULL ||
        strstr(s, "tvposterlg.png") != NULL ||
        strstr(s, "tvpostersm.png") != NULL;
    if (!is_boxart) return false;

    DWORD tid = 0;
    // Pattern 1: 66acd000-77fe-1000-9115-d802<8hex>/
    const char* guid_marker = "66acd000-77fe-1000-9115-d802";
    for (const char* p = s; *p; ++p) {
        if (_strnicmp(p, guid_marker, 28) == 0) {
            if (LibParseHexU32(p + 28, 8, &tid)) {
                return ResolveCoverUriForTitle(tid, NULL, out_uri);
            }
        }
    }

    // Pattern 2: /<8hex>/<locale>/largeboxart.jpg
    for (const char* p = s; *p; ++p) {
        if (*p == '/' && strlen(p + 1) >= 9 && p[9] == '/') {
            if (LibParseHexU32(p + 1, 8, &tid) && tid != 0) {
                if (ResolveCoverUriForTitle(tid, NULL, out_uri)) {
                    return true;
                }
            }
        }
    }
    return false;
}

inline bool FindIsAppByMarker(const char* szFileName) {
    if (!LibIsMarker(szFileName)) return false;
    if (g_lib_cs_state != 2) InitLibraryInject();

    bool is_app = false;
    EnterCriticalSection(&g_lib_cs);
    for (int i = 0; i < g_lib_count; ++i) {
        if (!g_lib_items[i].is_stfs && _stricmp(g_lib_items[i].marker, szFileName) == 0) {
            is_app = g_lib_items[i].is_app;
            break;
        }
    }
    LeaveCriticalSection(&g_lib_cs);
    return is_app;
}

inline bool FindIconUriByMarker(const char* marker, WCHAR out_uri[260]) {
    if (!out_uri) return false;
    out_uri[0] = 0;
    if (!LibIsMarker(marker)) return false;
    if (g_lib_cs_state != 2) InitLibraryInject();

    bool found = false;
    char icon[96];
    icon[0] = '\0';
    EnterCriticalSection(&g_lib_cs);
    for (int i = 0; i < g_lib_count; ++i) {
        if (!g_lib_items[i].is_stfs && _stricmp(g_lib_items[i].marker, marker) == 0) {
            if (LibStartsWithI(g_lib_items[i].icon_path, "common://") ||
                LibStartsWithI(g_lib_items[i].icon_path, "SharedUI#")) {
                LibStrCopy(icon, sizeof(icon), g_lib_items[i].icon_path);
                found = true;
            }
            break;
        }
    }
    LeaveCriticalSection(&g_lib_cs);
    if (found) {
        LibWcsCopyAscii(out_uri, 260, icon);
        return true;
    }
    return false;
}

inline bool FindCustomEntryByMarkerOrTid(const char* szFileName, DWORD tid, char out_launch[240]) {
    if (!out_launch) return false;
    out_launch[0] = '\0';
    if (!LibIsMarker(szFileName)) return false;
    if (g_lib_cs_state != 2) InitLibraryInject();

    bool found = false;
    EnterCriticalSection(&g_lib_cs);
    for (int i = 0; i < g_lib_count; ++i) {
        if (g_lib_items[i].is_stfs) continue;
        if (_stricmp(g_lib_items[i].marker, szFileName) == 0) {
            LibStrCopy(out_launch, 240, g_lib_items[i].launch);
            found = (out_launch[0] != '\0');
            break;
        }
    }
    if (!found && tid != 0) {
        for (int i = 0; i < g_lib_count; ++i) {
            if (g_lib_items[i].is_stfs) continue;
            if (g_lib_items[i].effective_tid == tid) {
                LibStrCopy(out_launch, 240, g_lib_items[i].launch);
                found = (out_launch[0] != '\0');
                break;
            }
        }
    }
    LeaveCriticalSection(&g_lib_cs);
    return found;
}

inline bool FindTitleOverride(DWORD tid, const char* szFileName, WCHAR out_wtitle[64]) {
    if (!out_wtitle) return false;
    out_wtitle[0] = 0;
    if (g_lib_cs_state != 2) InitLibraryInject();

    bool found = false;
    const bool is_m = LibIsMarker(szFileName);
    EnterCriticalSection(&g_lib_cs);
    if (is_m) {
        for (int i = 0; i < g_lib_count; ++i) {
            if (!g_lib_items[i].is_stfs && _stricmp(g_lib_items[i].marker, szFileName) == 0) {
                if (g_lib_items[i].title_w[0] != 0) {
                    LibWcsCopySafe(out_wtitle, 64, g_lib_items[i].title_w);
                    found = true;
                }
                break;
            }
        }
    } else if (tid != 0) {
        for (int i = 0; i < g_lib_count; ++i) {
            if (g_lib_items[i].is_stfs && g_lib_items[i].orig_tid == tid && g_lib_items[i].title_w[0] != 0) {
                LibWcsCopySafe(out_wtitle, 64, g_lib_items[i].title_w);
                found = true;
                break;
            }
        }
    }
    LeaveCriticalSection(&g_lib_cs);
    return found;
}

}  // namespace metro360
