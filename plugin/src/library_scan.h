#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "kernel_ext.h"
#include "nt_io.h"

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
    PluginSnprintf(dst, cap, "%s", src);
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
    return PluginStricmp(s + sl - fl, suffix) == 0;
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

    HANDLE h = NtOpenRead(path);
    if (!h) return false;

    uint8_t hdr[4096];
    uint32_t got = 0;
    bool ok = NtReadBytes(h, hdr, sizeof(hdr), &got);
    if (!ok || got < 0x20 || memcmp(hdr, "XEX2", 4) != 0) {
        NtClose(h);
        return false;
    }

    uint32_t opt_count = 0;
    memcpy(&opt_count, hdr + 0x14, 4);
    bool found = false;
    if (opt_count <= 256) {
        for (uint32_t i = 0; i < opt_count; ++i) {
            const uint32_t off = 0x18u + i * 8u;
            if (off + 8u > got) break;
            uint32_t key = 0, val = 0;
            memcpy(&key, hdr + off, 4);
            memcpy(&val, hdr + off + 4u, 4);
            if (key == 0x00040006u) {  // XEX_HEADER_EXECUTION_INFO
                uint32_t tid = 0;
                if (val + 0x10u <= got) {
                    memcpy(&tid, hdr + val + 0x0Cu, 4);
                    found = (tid != 0);
                } else {
                    uint64_t pos = static_cast<uint64_t>(val + 0x0Cu);
                    uint32_t got2 = 0;
                    if (NtReadBytes(h, &tid, 4, &got2, &pos) && got2 == 4 && tid != 0) {
                        found = true;
                    }
                }
                if (found) {
                    PluginSnprintf(out_tid, 9, "%08X", tid);
                }
                break;
            }
        }
    }

    NtClose(h);
    return found;
}

inline bool ReadStfsInfo(const char* path, char out_tid[9], uint32_t* out_type, char out_name[96]) {
    if (out_tid) out_tid[0] = '\0';
    if (out_type) *out_type = 0;
    if (out_name) out_name[0] = '\0';
    if (!path) return false;

    HANDLE h = NtOpenRead(path);
    if (!h) return false;

    uint32_t sz = 0;
    if (!NtGetFileSize(h, &sz) || sz < 0x1000u) {
        NtClose(h);
        return false;
    }

    uint8_t buf[0x600];
    uint32_t got = 0;
    bool ok = NtReadBytes(h, buf, sizeof(buf), &got);
    NtClose(h);
    if (!ok || got < 0x520u) return false;

    if (memcmp(buf, "CON ", 4) != 0 &&
        memcmp(buf, "LIVE", 4) != 0 &&
        memcmp(buf, "PIRS", 4) != 0) {
        return false;
    }

    uint32_t ctype = 0, tid = 0;
    memcpy(&ctype, buf + 0x344, 4);
    memcpy(&tid,   buf + 0x360, 4);
    if (out_type) *out_type = ctype;
    if (out_tid && tid != 0) {
        PluginSnprintf(out_tid, 9, "%08X", tid);
    }

    if (out_name) {
        XWCHAR wname[65];
        memset(wname, 0, sizeof(wname));
        memcpy(wname, buf + 0x411, 64 * sizeof(XWCHAR));
        wname[64] = 0;
        Utf16ToUtf8(wname, 64, out_name, 96);
        LibSanitizeTitle(out_name);
    }

    return true;
}

static inline bool HasLaunchDuplicate(const ScannedMedia* items, int count, const char* launch) {
    for (int i = 0; i < count; ++i) {
        if (PluginStricmp(items[i].launch, launch) == 0) return true;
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

    NtDirIter it;
    if (!NtDirOpen(&it, dir)) return;

    bool has_default = false;
    char default_full[260];
    default_full[0] = '\0';

    struct SubEntry { char name[128]; bool is_dir; };
    SubEntry subs[40];
    int sub_cnt = 0;

    NtDirEntry ent;
    while (NtDirNext(&it, &ent)) {
        if ((ent.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            if (sub_cnt < 40) {
                LibCopyStr(subs[sub_cnt].name, sizeof(subs[sub_cnt].name), ent.name);
                subs[sub_cnt].is_dir = true;
                sub_cnt++;
            }
        } else {
            if (PluginStricmp(ent.name, "default.xex") == 0) {
                has_default = true;
                PluginSnprintf(default_full, sizeof(default_full), "%s\\%s", dir, ent.name);
            } else if (LibEndsWithI(ent.name, ".xex") &&
                       !LibEndsWithI(ent.name, "_old.xex") &&
                       PluginStricmp(ent.name, "metro360-redux.xex") != 0 &&
                       sub_cnt < 40) {
                LibCopyStr(subs[sub_cnt].name, sizeof(subs[sub_cnt].name), ent.name);
                subs[sub_cnt].is_dir = false;
                sub_cnt++;
            }
        }
    }
    NtDirClose(&it);

    if (has_default && depth >= 1 && *io_count < max_items) {
        if (!HasLaunchDuplicate(out_items, *io_count, default_full)) {
            ScannedMedia& sm = out_items[(*io_count)++];
            memset(&sm, 0, sizeof(sm));
            LibCopyStr(sm.kind, sizeof(sm.kind), kind);
            LibCopyStr(sm.launch, sizeof(sm.launch), default_full);
            FolderBaseName(dir, sm.title);
            ReadXexTitleId(default_full, sm.title_id);
        }
        return;
    }

    for (int i = 0; i < sub_cnt && *io_count < max_items; ++i) {
        char full[260];
        PluginSnprintf(full, sizeof(full), "%s\\%s", dir, subs[i].name);
        if (subs[i].is_dir) {
            if (depth < 2 && PluginStricmp(subs[i].name, "metro360") != 0) {
                ScanXexDirRecursive(full, kind, depth + 1, out_items, io_count, max_items);
            }
        } else {
            if (!HasLaunchDuplicate(out_items, *io_count, full)) {
                ScannedMedia& sm = out_items[(*io_count)++];
                memset(&sm, 0, sizeof(sm));
                LibCopyStr(sm.kind, sizeof(sm.kind), kind);
                LibCopyStr(sm.launch, sizeof(sm.launch), full);
                StemName(subs[i].name, sm.title);
                ReadXexTitleId(full, sm.title_id);
            }
        }
    }
}

static inline void ScanContentPackages(ScannedMedia* out_items, int* io_count, int max_items) {
    const char* base = "hdd1:\\Content\\0000000000000000";
    NtDirIter it;
    if (!NtDirOpen(&it, base)) return;

    char tids[128][12];
    int tid_cnt = 0;
    NtDirEntry ent;
    while (NtDirNext(&it, &ent)) {
        if ((ent.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 && IsEightHex(ent.name) && tid_cnt < 128) {
            LibCopyStr(tids[tid_cnt], sizeof(tids[tid_cnt]), ent.name);
            tid_cnt++;
        }
    }
    NtDirClose(&it);

    const char* subdirs[2] = { "00007000", "000D0000" };
    for (int t = 0; t < tid_cnt && *io_count < max_items; ++t) {
        for (int s = 0; s < 2 && *io_count < max_items; ++s) {
            char dir_path[160];
            PluginSnprintf(dir_path, sizeof(dir_path), "%s\\%s\\%s", base, tids[t], subdirs[s]);

            NtDirIter pit;
            if (!NtDirOpen(&pit, dir_path)) continue;

            NtDirEntry pent;
            while (NtDirNext(&pit, &pent)) {
                if ((pent.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
                if (LibEndsWithI(pent.name, ".data")) continue;
                if (pent.size < 0x1000u) continue;
                if (*io_count >= max_items) break;

                char pkg_path[220];
                PluginSnprintf(pkg_path, sizeof(pkg_path), "%s\\%s", dir_path, pent.name);

                char launch[240];
                PluginSnprintf(launch, sizeof(launch), "@stfs:%s", pkg_path);
                if (HasLaunchDuplicate(out_items, *io_count, launch)) continue;

                char tid[9];
                char name[96];
                uint32_t ctype = 0;
                if (ReadStfsInfo(pkg_path, tid, &ctype, name)) {
                    if (ctype == 0x00007000u || ctype == 0x000D0000u) {
                        ScannedMedia& sm = out_items[(*io_count)++];
                        memset(&sm, 0, sizeof(sm));
                        LibCopyStr(sm.kind, sizeof(sm.kind), "game");
                        LibCopyStr(sm.title_id, sizeof(sm.title_id), tid[0] ? tid : tids[t]);
                        LibCopyStr(sm.title, sizeof(sm.title), name[0] ? name : tids[t]);
                        LibCopyStr(sm.launch, sizeof(sm.launch), launch);
                    }
                }
            }
            NtDirClose(&pit);
        }
    }
}

inline int ScanMediaItems(ScannedMedia* out_items, int max_items) {
    if (!out_items || max_items <= 0) return 0;
    int count = 0;

    ScanContentPackages(out_items, &count, max_items);

    const char* game_roots[] = { "hdd1:\\Games", "hdd1:\\Ports" };
    for (int i = 0; i < 2 && count < max_items; ++i) {
        ScanXexDirRecursive(game_roots[i], "game", 0, out_items, &count, max_items);
    }

    const char* app_roots[] = { "hdd1:\\Apps", "hdd1:\\Utils", "hdd1:\\Homebrew", "hdd1:\\Emulators" };
    for (int i = 0; i < 4 && count < max_items; ++i) {
        ScanXexDirRecursive(app_roots[i], "app", 0, out_items, &count, max_items);
    }

    return count;
}

}  // namespace metro360
