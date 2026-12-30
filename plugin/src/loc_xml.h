#pragma once

#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kernel_ext.h"

namespace metro360 {

static const DWORD kLangRussian = 0x0Cu;  // XC_LANGUAGE_RUSSIAN

inline DWORD GetConsoleLanguageCode() {
    return XGetLanguage();
}

inline bool IsConsoleRussian() {
    return GetConsoleLanguageCode() == kLangRussian;
}

struct LocPair {
    const char* ru;
    const char* en;
};

static const LocPair kManifestStrings[] = {
    { "\xD0\xB4\xD0\xBE\xD0\xBC\xD0\xB0\xD1\x88\xD0\xBD\xD1\x8F\xD1\x8F", "home" },
    { "\xD0\x94\xD0\xBE\xD0\xBC\xD0\xB0\xD1\x88\xD0\xBD\xD1\x8F\xD1\x8F", "Home" },
    { "\xD0\xB8\xD0\xB3\xD1\x80\xD1\x8B", "games" },
    { "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "apps" },
    { "\xD0\xBD\xD0\xB0\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB9\xD0\xBA\xD0\xB8", "settings" },
    { "\xD0\x9C\xD0\xBE\xD0\xB8 \xD0\xB8\xD0\xB3\xD1\x80\xD1\x8B", "My Games" },
    { "\xD0\x9C\xD0\xBE\xD0\xB8 \xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "My Apps" },
    { "\xD0\x9D\xD0\xB5\xD0\xB4\xD0\xB0\xD0\xB2\xD0\xBD\xD0\xB8\xD0\xB5", "Recent" },
    { "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Apps" },
    { "\xD0\x9C\xD0\xB0\xD0\xB3\xD0\xB0\xD0\xB7\xD0\xB8\xD0\xBD", "Store" },
    { "\xD0\x9C\xD0\xB0\xD0\xBA\xD0\xB5\xD1\x82 \xD0\xB4\xD0\xB0\xD1\x88\xD0\xB1\xD0\xBE\xD1\x80\xD0\xB4\xD0\xB0", "Dashboard Layout" },
    { "\xD0\xA0\xD0\xB5\xD0\xB4\xD0\xB0\xD0\xBA\xD1\x82\xD0\xBE\xD1\x80 \xD0\xBC\xD0\xB0\xD0\xBA\xD0\xB5\xD1\x82\xD0\xB0", "Layout Editor" },
    { "\xD0\xA5\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB8\xD0\xBB\xD0\xB8\xD1\x89\xD0\xB5", "Storage" },
    { "\xD0\xA1\xD0\xB5\xD1\x82\xD1\x8C", "Network" },
    { "\xD0\xA1\xD0\xB8\xD1\x81\xD1\x82\xD0\xB5\xD0\xBC\xD0\xB0", "System" },
    { "\xD0\x9F\xD1\x80\xD0\xBE\xD1\x84\xD0\xB8\xD0\xBB\xD1\x8C", "Profile" },
    { "\xD0\x9F\xD1\x80\xD0\xB5\xD0\xB4\xD0\xBF\xD0\xBE\xD1\x87\xD1\x82\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Preferences" },
    { "\xD0\xA1\xD0\xB5\xD0\xBC\xD0\xB5\xD0\xB9\xD0\xBD\xD1\x8B\xD0\xB5 \xD0\xBD\xD0\xB0\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB9\xD0\xBA\xD0\xB8", "Family Settings" },
    { "\xD0\xA1\xD0\xB5\xD0\xBC\xD0\xB5\xD0\xB9\xD0\xBD\xD1\x8B\xD0\xB5", "Family" },
    { "\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB7\xD0\xB0\xD0\xB3\xD1\x80\xD1\x83\xD0\xB7\xD0\xBA\xD0\xB0", "Reboot" },
    { "\xD0\x9E\xD0\xB1\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB8\xD1\x82\xD1\x8C \xD0\xB4\xD0\xB0\xD1\x88", "Reload Dash" },
    { "\xD0\x92\xD1\x8B\xD0\xBA\xD0\xBB\xD1\x8E\xD1\x87\xD0\xB8\xD1\x82\xD1\x8C", "Turn Off" },
    { "\xD0\x92\xD0\xB8\xD0\xB4\xD0\xB5\xD0\xBE", "Video" },
    { "\xD0\x9C\xD1\x83\xD0\xB7\xD1\x8B\xD0\xBA\xD0\xB0", "Music" },
    { "\xD0\x98\xD0\xB7\xD0\xBE\xD0\xB1\xD1\x80\xD0\xB0\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Pictures" },
    { "\xD0\xA3\xD1\x81\xD1\x82\xD0\xB0\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBD\xD1\x8B\xD0\xB5", "Installed" },
    { "\xD0\x9D\xD0\xB0\xD0\xB7\xD0\xB0\xD0\xB4", "Back" },
    { "\xD0\x9F\xD0\xBE\xD0\xBF\xD1\x83\xD0\xBB\xD1\x8F\xD1\x80\xD0\xBD\xD0\xBE\xD0\xB5", "Featured" },
    { "\xD0\x9A\xD0\xB0\xD1\x82\xD0\xB0\xD0\xBB\xD0\xBE\xD0\xB3 (\xD1\x81\xD0\xBA\xD0\xBE\xD1\x80\xD0\xBE)", "Catalog (soon)" },
    { "\xD0\x9C\xD0\xB0\xD0\xBA\xD0\xB5\xD1\x82\xD1\x8B", "Layouts" },
    { "\xD0\xA1\xD0\xB5\xD1\x82\xD0\xBA\xD0\xB0 4\xC3\x97" "2", "4\xC3\x97" "2 Grid" },
    { "\xD0\xA1\xD0\xB5\xD1\x82\xD0\xBA\xD0\xB0 4x2", "4x2 Grid" },
    { "\xD0\x9A\xD0\xBB\xD0\xB0\xD1\x81\xD1\x81\xD0\xB8\xD0\xBA\xD0\xB0 Metro", "Classic Metro" },
    { "\xD0\x93\xD0\xB5\xD1\x80\xD0\xBE\xD0\xB9 \xD0\xBF\xD0\xBE \xD1\x86\xD0\xB5\xD0\xBD\xD1\x82\xD1\x80\xD1\x83", "Center Hero" },
    { "\xD0\x9C\xD0\xB8\xD0\xBD\xD0\xB8\xD0\xBC\xD0\xB0\xD0\xBB\xD0\xB8\xD0\xB7\xD0\xBC", "Minimal" },
    { "\xD0\x94\xD0\xB8\xD1\x81\xD0\xBA \xD0\xB2 \xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB5", "Disc in Tray" },
};

inline bool TranslateManifestXml(const char* src_path, const char* dst_path, bool to_russian) {
    HANDLE hIn = CreateFileA(src_path, GENERIC_READ, FILE_SHARE_READ, NULL,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hIn == INVALID_HANDLE_VALUE) return false;
    DWORD sz = GetFileSize(hIn, NULL);
    if (sz == 0 || sz == static_cast<DWORD>(-1) || sz > 262144u) {
        CloseHandle(hIn);
        return false;
    }
    char* src = static_cast<char*>(SysAlloc(sz + 1));
    if (!src) { CloseHandle(hIn); return false; }
    DWORD got = 0;
    bool rok = ReadFile(hIn, src, sz, &got, NULL) && got == sz;
    CloseHandle(hIn);
    if (!rok) { SysFree(src); return false; }
    src[sz] = '\0';

    const size_t out_cap = sz * 2 + 256;
    char* dst = static_cast<char*>(SysAlloc(out_cap));
    if (!dst) { SysFree(src); return false; }

    const size_t num_pairs = sizeof(kManifestStrings) / sizeof(kManifestStrings[0]);
    size_t di = 0;
    const char* p = src;
    while (*p && di + 2 < out_cap) {
        // Only translate exact text between '>' and '<'
        if (*p == '>') {
            dst[di++] = *p++;
            const char* txt_end = strchr(p, '<');
            if (!txt_end) continue;
            size_t tlen = static_cast<size_t>(txt_end - p);
            const char* rep = NULL;
            if (tlen > 0 && tlen < 96) {
                for (size_t i = 0; i < num_pairs; ++i) {
                    const char* from = to_russian ? kManifestStrings[i].en : kManifestStrings[i].ru;
                    const char* to   = to_russian ? kManifestStrings[i].ru : kManifestStrings[i].en;
                    if (strlen(from) == tlen && memcmp(p, from, tlen) == 0) {
                        rep = to;
                        break;
                    }
                }
            }
            if (rep) {
                size_t rlen = strlen(rep);
                if (di + rlen + 1 < out_cap) {
                    memcpy(dst + di, rep, rlen);
                    di += rlen;
                }
            } else {
                if (di + tlen + 1 < out_cap) {
                    memcpy(dst + di, p, tlen);
                    di += tlen;
                }
            }
            p = txt_end;
        } else {
            dst[di++] = *p++;
        }
    }
    dst[di] = '\0';
    SysFree(src);

    char tmp[180];
    _snprintf(tmp, sizeof(tmp) - 1, "%s.tmp", dst_path);
    tmp[sizeof(tmp) - 1] = '\0';
    HANDLE hOut = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hOut == INVALID_HANDLE_VALUE) { SysFree(dst); return false; }
    DWORD wrote = 0;
    bool wok = WriteFile(hOut, dst, static_cast<DWORD>(di), &wrote, NULL) && wrote == static_cast<DWORD>(di);
    if (wok) FlushFileBuffers(hOut);
    CloseHandle(hOut);
    SysFree(dst);
    if (!wok) { DeleteFileA(tmp); return false; }
    DeleteFileA(dst_path);
    return MoveFileA(tmp, dst_path) != 0;
}

}  // namespace metro360
