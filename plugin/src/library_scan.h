#pragma once

#include <xtl.h>
#include <stdio.h>
#include <string.h>

namespace metro360 {

struct ScannedMedia {
    char kind[8];      // "game" or "app"
    char title_id[12]; // 8 uppercase hex chars or ""
    char title[96];    // UTF-8 display name
    char launch[220];  // "hdd1:\\..." or "@stfs:hdd1:\\..."
};

static inline void LibCopyStr(char* dst, size_t cap, const char* src) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    _snprintf(dst, cap - 1, "%s", src);
    dst[cap - 1] = '\0';
}

static inline void LibSanitizeTitle(char* s) {
    if (!s) return;
    for (char* p = s; *p; ++p) {
        if (*p == '|' || *p == '\r' || *p == '\n' || *p == '\t') {
            *p = ' ';
        }
    }
    size_t len = strlen(s);
    while (len > 0 && s[len - 1] == ' ') s[--len] = '\0';
}

static inline bool LibEndsWithI(const char* s, const char* suffix) {
    if (!s || !suffix) return false;
    size_t sl = strlen(s);
    size_t fl = strlen(suffix);
    if (sl < fl) return false;
    return _stricmp(s + sl - fl, suffix) == 0;
}

static inline bool IsEightHex(const char* s) {
    if (!s || strlen(s) != 8) return false;
    for (int i = 0; i < 8; ++i) {
        char c = s[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
        if (!ok) return false;
    }
    return true;
}

inline bool ReadXexTitleId(const char* path, char out_tid[9]) {
    if (!out_tid) return false;
    out_tid[0] = '\0';
    if (!path) return false;

    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;

    BYTE hdr[4096];
    DWORD got = 0;
    BOOL ok = ReadFile(h, hdr, sizeof(hdr), &got, NULL);
    if (!ok || got < 0x20 || memcmp(hdr, "XEX2", 4) != 0) {
        CloseHandle(h);
        return false;
    }

    // Xbox 360 PPC is big-endian, so DWORDs in XEX2 header are native order.
    const DWORD opt_count = *reinterpret_cast<const DWORD*>(hdr + 0x14);
    bool found = false;
    if (opt_count <= 256) {
        for (DWORD i = 0; i < opt_count; ++i) {
            const DWORD off = 0x18u + i * 8u;
            if (off + 8u > got) break;
            const DWORD key = *reinterpret_cast<const DWORD*>(hdr + off);
            const DWORD val = *reinterpret_cast<const DWORD*>(hdr + off + 4u);
            if (key == 0x00040006u) {  // XEX_HEADER_EXECUTION_INFO
                DWORD tid = 0;
                if (val + 0x10u <= got) {
                    tid = *reinterpret_cast<const DWORD*>(hdr + val + 0x0Cu);
                    found = (tid != 0);
                } else {
                    if (SetFilePointer(h, static_cast<LONG>(val + 0x0Cu), NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER) {
                        DWORD got2 = 0;
                        if (ReadFile(h, &tid, 4, &got2, NULL) && got2 == 4 && tid != 0) {
                            found = true;
                        }
                    }
                }
                if (found) {
                    _snprintf(out_tid, 9, "%08lX", static_cast<unsigned long>(tid));
                    out_tid[8] = '\0';
                }
                break;
            }
        }
    }

    CloseHandle(h);
    return found;
}

inline bool ReadStfsInfo(const char* path, char out_tid[9], DWORD* out_type, char out_name[96]) {
    if (out_tid) out_tid[0] = '\0';
    if (out_type) *out_type = 0;
    if (out_name) out_name[0] = '\0';
    if (!path) return false;

    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;

    const DWORD sz = GetFileSize(h, NULL);
    if (sz == static_cast<DWORD>(-1) || sz < 0x1000u) {
        CloseHandle(h);
        return false;
    }

    BYTE buf[0x600];
    DWORD got = 0;
    BOOL ok = ReadFile(h, buf, sizeof(buf), &got, NULL);
    CloseHandle(h);
    if (!ok || got < 0x520u) return false;

    if (memcmp(buf, "CON ", 4) != 0 &&
        memcmp(buf, "LIVE", 4) != 0 &&
        memcmp(buf, "PIRS", 4) != 0) {
        return false;
    }

    // Native big-endian DWORDs on Xbox 360 PPC.
    const DWORD ctype = *reinterpret_cast<const DWORD*>(buf + 0x344);
    const DWORD tid   = *reinterpret_cast<const DWORD*>(buf + 0x360);
    if (out_type) *out_type = ctype;
    if (out_tid && tid != 0) {
        _snprintf(out_tid, 9, "%08lX", static_cast<unsigned long>(tid));
        out_tid[8] = '\0';
    }

    if (out_name) {
        // UTF-16BE DisplayName at offset 0x411 (native WCHAR on Xbox 360 PPC).
        // Copy to aligned stack buffer first to avoid unaligned access!
        WCHAR wname[65];
        ZeroMemory(wname, sizeof(wname));
        memcpy(wname, buf + 0x411, 64 * sizeof(WCHAR));
        wname[64] = 0;
        WideCharToMultiByte(CP_UTF8, 0, wname, -1, out_name, 95, NULL, NULL);
        out_name[95] = '\0';
        LibSanitizeTitle(out_name);
    }

    return true;
}

static inline bool HasLaunchDuplicate(const ScannedMedia* items, int count, const char* launch) {
    for (int i = 0; i < count; ++i) {
        if (_stricmp(items[i].launch, launch) == 0) return true;
    }
    return false;
}

static inline void FolderBaseName(const char* dir_path, char out[96]) {
    if (!out) return;
    out[0] = '\0';
    if (!dir_path) return;
    const char* last = strrchr(dir_path, '\\');
    LibCopyStr(out, 96, last ? (last + 1) : dir_path);
    LibSanitizeTitle(out);
}

static inline void StemName(const char* fname, char out[96]) {
    if (!out) return;
    LibCopyStr(out, 96, fname ? fname : "");
    char* dot = strrchr(out, '.');
    if (dot) *dot = '\0';
    LibSanitizeTitle(out);
}

static inline void ScanXexDirRecursive(
    const char* dir,
    const char* kind,
    int depth,
    ScannedMedia* out_items,
    int* io_count,
    int max_items
) {
    if (depth > 2 || *io_count >= max_items) return;

    char pattern[260];
    _snprintf(pattern, sizeof(pattern) - 1, "%s\\*", dir);
    pattern[sizeof(pattern) - 1] = '\0';

    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;

    // Pass 1: prefer default.xex in this directory so we don't duplicate helper xexes inside app folders.
    bool has_default = false;
    char default_full[260];
    default_full[0] = '\0';

    struct SubEntry { char name[128]; bool is_dir; };
    SubEntry subs[40];
    int sub_cnt = 0;

    do {
        if (fd.cFileName[0] == '.' && (fd.cFileName[1] == '\0' || (fd.cFileName[1] == '.' && fd.cFileName[2] == '\0'))) {
            continue;
        }
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            if (sub_cnt < 40) {
                LibCopyStr(subs[sub_cnt].name, sizeof(subs[sub_cnt].name), fd.cFileName);
                subs[sub_cnt].is_dir = true;
                sub_cnt++;
            }
        } else {
            if (_stricmp(fd.cFileName, "default.xex") == 0) {
                has_default = true;
                _snprintf(default_full, sizeof(default_full) - 1, "%s\\%s", dir, fd.cFileName);
                default_full[sizeof(default_full) - 1] = '\0';
            } else if (LibEndsWithI(fd.cFileName, ".xex") &&
                       !LibEndsWithI(fd.cFileName, "_old.xex") &&
                       _stricmp(fd.cFileName, "metro360-redux.xex") != 0 &&
                       sub_cnt < 40) {
                LibCopyStr(subs[sub_cnt].name, sizeof(subs[sub_cnt].name), fd.cFileName);
                subs[sub_cnt].is_dir = false;
                sub_cnt++;
            }
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);

    if (has_default && depth >= 1 && *io_count < max_items) {
        if (!HasLaunchDuplicate(out_items, *io_count, default_full)) {
            ScannedMedia& it = out_items[(*io_count)++];
            ZeroMemory(&it, sizeof(it));
            LibCopyStr(it.kind, sizeof(it.kind), kind);
            LibCopyStr(it.launch, sizeof(it.launch), default_full);
            FolderBaseName(dir, it.title);
            ReadXexTitleId(default_full, it.title_id);
        }
        return;  // Don't double-list sibling helper XEXs in a folder with default.xex
    }

    for (int i = 0; i < sub_cnt && *io_count < max_items; ++i) {
        char full[260];
        _snprintf(full, sizeof(full) - 1, "%s\\%s", dir, subs[i].name);
        full[sizeof(full) - 1] = '\0';
        if (subs[i].is_dir) {
            if (depth < 2 && _stricmp(subs[i].name, "metro360") != 0) {
                ScanXexDirRecursive(full, kind, depth + 1, out_items, io_count, max_items);
            }
        } else {
            if (!HasLaunchDuplicate(out_items, *io_count, full)) {
                ScannedMedia& it = out_items[(*io_count)++];
                ZeroMemory(&it, sizeof(it));
                LibCopyStr(it.kind, sizeof(it.kind), kind);
                LibCopyStr(it.launch, sizeof(it.launch), full);
                StemName(subs[i].name, it.title);
                ReadXexTitleId(full, it.title_id);
            }
        }
    }
}

static inline void ScanContentPackages(ScannedMedia* out_items, int* io_count, int max_items) {
    const char* base = "hdd1:\\Content\\0000000000000000";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("hdd1:\\Content\\0000000000000000\\*", &fd);
    if (h == INVALID_HANDLE_VALUE) return;

    char tids[128][12];
    int tid_cnt = 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 && IsEightHex(fd.cFileName) && tid_cnt < 128) {
            LibCopyStr(tids[tid_cnt], sizeof(tids[tid_cnt]), fd.cFileName);
            tid_cnt++;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);

    const char* subdirs[2] = { "00007000", "000D0000" };  // GOD & XBLA
    for (int t = 0; t < tid_cnt && *io_count < max_items; ++t) {
        for (int s = 0; s < 2 && *io_count < max_items; ++s) {
            char pat[160];
            _snprintf(pat, sizeof(pat) - 1, "%s\\%s\\%s\\*", base, tids[t], subdirs[s]);
            pat[sizeof(pat) - 1] = '\0';

            WIN32_FIND_DATAA pfd;
            HANDLE hp = FindFirstFileA(pat, &pfd);
            if (hp == INVALID_HANDLE_VALUE) continue;

            do {
                if ((pfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
                if (LibEndsWithI(pfd.cFileName, ".data")) continue;
                if (pfd.nFileSizeHigh == 0 && pfd.nFileSizeLow < 0x1000u) continue;
                if (*io_count >= max_items) break;

                char pkg_path[220];
                _snprintf(pkg_path, sizeof(pkg_path) - 1, "%s\\%s\\%s\\%s", base, tids[t], subdirs[s], pfd.cFileName);
                pkg_path[sizeof(pkg_path) - 1] = '\0';

                char launch[240];
                _snprintf(launch, sizeof(launch) - 1, "@stfs:%s", pkg_path);
                launch[sizeof(launch) - 1] = '\0';
                if (HasLaunchDuplicate(out_items, *io_count, launch)) continue;

                char tid[9];
                char name[96];
                DWORD ctype = 0;
                if (ReadStfsInfo(pkg_path, tid, &ctype, name)) {
                    if (ctype == 0x00007000u || ctype == 0x000D0000u) {
                        ScannedMedia& it = out_items[(*io_count)++];
                        ZeroMemory(&it, sizeof(it));
                        LibCopyStr(it.kind, sizeof(it.kind), "game");
                        LibCopyStr(it.title_id, sizeof(it.title_id), tid[0] ? tid : tids[t]);
                        LibCopyStr(it.title, sizeof(it.title), name[0] ? name : tids[t]);
                        LibCopyStr(it.launch, sizeof(it.launch), launch);
                    }
                }
            } while (FindNextFileA(hp, &pfd));
            FindClose(hp);
        }
    }
}

inline int ScanMediaItems(ScannedMedia* out_items, int max_items) {
    if (!out_items || max_items <= 0) return 0;
    int count = 0;

    // 1. GOD & XBLA installed packages under Content\0000000000000000
    ScanContentPackages(out_items, &count, max_items);

    // 2. Extracted .xex games
    const char* game_roots[] = { "hdd1:\\Games", "hdd1:\\Ports" };
    for (int i = 0; i < 2 && count < max_items; ++i) {
        ScanXexDirRecursive(game_roots[i], "game", 0, out_items, &count, max_items);
    }

    // 3. Apps & Homebrew
    const char* app_roots[] = { "hdd1:\\Apps", "hdd1:\\Utils", "hdd1:\\Homebrew", "hdd1:\\Emulators" };
    for (int i = 0; i < 4 && count < max_items; ++i) {
        ScanXexDirRecursive(app_roots[i], "app", 0, out_items, &count, max_items);
    }

    return count;
}

}  // namespace metro360
