// metro360-redux - Sandboxed layout-only LAN sync server (TCP/UDP 36088).
//
// Zero XBDM dependency: lets Metro360Studio discover the console via UDP
// broadcast and read/write ONLY files under metro360:\ (dashhome.xml,
// layouts.xml, layouts\*.xml, previews\*.jpg, active_layout.txt).

#include "net_sync.h"
#include "kernel_ext.h"
#include "accent.h"
#include "library_scan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

enum {
    kCallerSysApp     = 2,       // XNCALLER_SYSAPP
    kSoMarkInsecure   = 0x5801,  // SO_MARKINSECURE (allow plain LAN TCP/UDP)
    kMaxXmlBytes      = 262144,  // 256 KB
    kMaxPreviewBytes  = 524288,  // 512 KB
    kMaxLineLen       = 512,
};

extern "C" {
    int    WINAPI NetDll_XNetStartup(DWORD xnc, XNetStartupParams* xnsp);
    int    WINAPI NetDll_XNetCleanup(DWORD xnc);
    DWORD  WINAPI NetDll_XNetGetEthernetLinkStatus(DWORD xnc);
    int    WINAPI NetDll_WSAStartup(DWORD xnc, WORD wVersionRequested, LPWSADATA lpWSAData);
    int    WINAPI NetDll_WSACleanup(DWORD xnc);
    int    WINAPI NetDll_WSAGetLastError(void);
    SOCKET WINAPI NetDll_socket(DWORD xnc, int af, int type, int protocol);
    int    WINAPI NetDll_closesocket(DWORD xnc, SOCKET s);
    int    WINAPI NetDll_setsockopt(DWORD xnc, SOCKET s, int level, int optname, const char* optval, int optlen);
    int    WINAPI NetDll_bind(DWORD xnc, SOCKET s, const struct sockaddr* name, int namelen);
    int    WINAPI NetDll_listen(DWORD xnc, SOCKET s, int backlog);
    SOCKET WINAPI NetDll_accept(DWORD xnc, SOCKET s, struct sockaddr* addr, int* addrlen);
    int    WINAPI NetDll_select(DWORD xnc, int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds, const struct timeval* timeout);
    int    WINAPI NetDll_recv(DWORD xnc, SOCKET s, char* buf, int len, int flags);
    int    WINAPI NetDll_send(DWORD xnc, SOCKET s, const char* buf, int len, int flags);
    int    WINAPI NetDll_recvfrom(DWORD xnc, SOCKET s, char* buf, int len, int flags, struct sockaddr* from, int* fromlen);
    int    WINAPI NetDll_sendto(DWORD xnc, SOCKET s, const char* buf, int len, int flags, const struct sockaddr* to, int tolen);
}

const char* kPluginDeviceDir  = "\\Device\\Harddisk0\\Partition1\\Plugins\\metro360";
const char* kHomePath         = "metro360:\\dashhome.xml";
const char* kLayoutsPath      = "metro360:\\layouts.xml";
const char* kLayoutsEnPath    = "metro360:\\layouts_en.xml";
const char* kLayoutsDir       = "metro360:\\layouts";
const char* kPreviewsDir      = "metro360:\\previews";
const char* kCoversDir        = "metro360:\\covers";
const char* kLibraryPath      = "metro360:\\library.json";
const char* kMyGamesPath      = "metro360:\\mygames.xml";
const char* kMyGamesEnPath    = "metro360:\\mygames_en.xml";
const char* kMyAppsPath       = "metro360:\\myapps.xml";
const char* kMyAppsEnPath     = "metro360:\\myapps_en.xml";
const char* kActiveLayoutPath = "metro360:\\active_layout.txt";

static volatile LONG*    g_running = NULL;
static metro360::LogFn   g_log     = NULL;
static metro360::MountFn g_mount   = NULL;

static void SyncLog(const char* fmt, ...) {
    if (!g_log) return;
    char buf[400];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    g_log("[sync] %s", buf);
}

static bool IsSafeFileName(const char* name, const char* ext) {
    if (!name || !ext) return false;
    const size_t len = strlen(name);
    const size_t elen = strlen(ext);
    if (len <= elen || len > 64) return false;
    if (_stricmp(name + len - elen, ext) != 0) return false;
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

static bool IsSafePresetId(const char* id) {
    if (!id) return false;
    const size_t len = strlen(id);
    if (len < 1 || len > 48) return false;
    for (size_t i = 0; i < len; ++i) {
        const char c = id[i];
        const bool ok =
            (c >= 'A' && c <= 'Z') ||
            (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
            c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

static void ReadActiveLayout(char* out, size_t out_size) {
    if (!out || out_size == 0) return;
    _snprintf(out, out_size - 1, "grid4x2.xml");
    out[out_size - 1] = '\0';
    HANDLE h = CreateFileA(kActiveLayoutPath, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    char tmp[80];
    DWORD got = 0;
    if (ReadFile(h, tmp, sizeof(tmp) - 1, &got, NULL) && got > 0) {
        tmp[got] = '\0';
        for (size_t i = 0; i < got; ++i) {
            if (tmp[i] == '\r' || tmp[i] == '\n' || tmp[i] == ' ' || tmp[i] == '|') {
                tmp[i] = '\0';
                break;
            }
        }
        if (IsSafeFileName(tmp, ".xml")) {
            _snprintf(out, out_size - 1, "%s", tmp);
            out[out_size - 1] = '\0';
        }
    }
    CloseHandle(h);
}

static void WriteActiveLayout(const char* fname) {
    HANDLE h = CreateFileA(kActiveLayoutPath, GENERIC_WRITE, 0, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD wrote = 0;
        WriteFile(h, fname, static_cast<DWORD>(strlen(fname)), &wrote, NULL);
        FlushFileBuffers(h);
        CloseHandle(h);
    }
}

static bool CopyLocalFile(const char* src_path, const char* dst_path) {
    HANDLE hSrc = CreateFileA(src_path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hSrc == INVALID_HANDLE_VALUE) return false;

    const DWORD sz = GetFileSize(hSrc, NULL);
    if (sz == 0 || sz == static_cast<DWORD>(-1) || sz > kMaxXmlBytes) {
        CloseHandle(hSrc);
        return false;
    }

    char tmp_path[180];
    _snprintf(tmp_path, sizeof(tmp_path) - 1, "%s.tmp", dst_path);
    tmp_path[sizeof(tmp_path) - 1] = '\0';

    HANDLE hDst = CreateFileA(tmp_path, GENERIC_WRITE, 0, NULL,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hDst == INVALID_HANDLE_VALUE) {
        CloseHandle(hSrc);
        return false;
    }

    char buf[4096];
    DWORD total = 0;
    bool ok = true;
    while (total < sz) {
        DWORD chunk = sz - total;
        if (chunk > sizeof(buf)) chunk = static_cast<DWORD>(sizeof(buf));
        DWORD got = 0, wrote = 0;
        if (!ReadFile(hSrc, buf, chunk, &got, NULL) || got == 0) { ok = false; break; }
        if (!WriteFile(hDst, buf, got, &wrote, NULL) || wrote != got) { ok = false; break; }
        total += wrote;
    }
    if (ok) FlushFileBuffers(hDst);
    CloseHandle(hDst);
    CloseHandle(hSrc);

    if (!ok || total != sz) {
        DeleteFileA(tmp_path);
        return false;
    }
    DeleteFileA(dst_path);
    if (!MoveFileA(tmp_path, dst_path)) {
        DeleteFileA(tmp_path);
        return false;
    }
    return true;
}

static bool SendAll(SOCKET s, const char* data, int len) {
    int sent = 0;
    while (sent < len) {
        int n = NetDll_send(kCallerSysApp, s, data + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

static bool SendLine(SOCKET s, const char* line) {
    return SendAll(s, line, static_cast<int>(strlen(line)));
}

static bool RecvExact(SOCKET s, char* buf, int len) {
    int got = 0;
    while (got < len) {
        int n = NetDll_recv(kCallerSysApp, s, buf + got, len - got, 0);
        if (n <= 0) return false;
        got += n;
    }
    return true;
}

static bool RecvLine(SOCKET s, char* out, int max_len) {
    int pos = 0;
    while (pos + 1 < max_len) {
        char ch = 0;
        int n = NetDll_recv(kCallerSysApp, s, &ch, 1, 0);
        if (n <= 0) return false;
        if (ch == '\r') continue;
        if (ch == '\n') {
            out[pos] = '\0';
            return true;
        }
        out[pos++] = ch;
    }
    out[pos] = '\0';
    return true;
}

static void SendFileResponse(SOCKET s, const char* path) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        SendLine(s, "ERR NOT_FOUND\n");
        return;
    }
    const DWORD sz = GetFileSize(h, NULL);
    if (sz == static_cast<DWORD>(-1) || sz > kMaxPreviewBytes) {
        CloseHandle(h);
        SendLine(s, "ERR BAD_SIZE\n");
        return;
    }
    char hdr[64];
    _snprintf(hdr, sizeof(hdr) - 1, "OK %lu\n", static_cast<unsigned long>(sz));
    hdr[sizeof(hdr) - 1] = '\0';
    if (!SendLine(s, hdr)) {
        CloseHandle(h);
        return;
    }
    char buf[4096];
    DWORD rem = sz;
    while (rem > 0) {
        DWORD want = (rem > sizeof(buf)) ? static_cast<DWORD>(sizeof(buf)) : rem;
        DWORD got = 0;
        if (!ReadFile(h, buf, want, &got, NULL) || got == 0) break;
        if (!SendAll(s, buf, static_cast<int>(got))) break;
        rem -= got;
    }
    CloseHandle(h);
}

static bool ReceiveAndWriteFile(SOCKET s, const char* target_path, DWORD size, bool expect_xml, bool expect_jpeg, bool expect_json = false) {
    const DWORD max_sz = expect_jpeg ? static_cast<DWORD>(kMaxPreviewBytes) : static_cast<DWORD>(kMaxXmlBytes);
    if (size == 0 || size > max_sz) {
        SendLine(s, "ERR BAD_SIZE\n");
        return false;
    }

    char* data = static_cast<char*>(malloc(size + 1));
    if (!data) {
        SendLine(s, "ERR OOM\n");
        return false;
    }
    if (!RecvExact(s, data, static_cast<int>(size))) {
        free(data);
        return false;
    }
    data[size] = '\0';

    if (expect_xml && strstr(data, "<manifest") == NULL) {
        free(data);
        SendLine(s, "ERR INVALID_XML\n");
        return false;
    }
    if (expect_json) {
        const char* p = data;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (*p != '{' && *p != '[') {
            free(data);
            SendLine(s, "ERR INVALID_JSON\n");
            return false;
        }
    }
    if (expect_jpeg) {
        const unsigned char* u = reinterpret_cast<const unsigned char*>(data);
        if (size < 4 || u[0] != 0xFF || u[1] != 0xD8) {
            free(data);
            SendLine(s, "ERR INVALID_JPEG\n");
            return false;
        }
    }

    char tmp_path[180];
    _snprintf(tmp_path, sizeof(tmp_path) - 1, "%s.tmp", target_path);
    tmp_path[sizeof(tmp_path) - 1] = '\0';

    HANDLE h = CreateFileA(tmp_path, GENERIC_WRITE, 0, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        free(data);
        SendLine(s, "ERR IO_OPEN\n");
        return false;
    }
    DWORD wrote = 0;
    const bool ok = WriteFile(h, data, size, &wrote, NULL) && (wrote == size);
    if (ok) FlushFileBuffers(h);
    CloseHandle(h);
    free(data);

    if (!ok) {
        DeleteFileA(tmp_path);
        SendLine(s, "ERR IO_WRITE\n");
        return false;
    }
    DeleteFileA(target_path);
    if (!MoveFileA(tmp_path, target_path)) {
        DeleteFileA(tmp_path);
        SendLine(s, "ERR IO_RENAME\n");
        return false;
    }

    char resp[64];
    _snprintf(resp, sizeof(resp) - 1, "OK %lu\n", static_cast<unsigned long>(size));
    resp[sizeof(resp) - 1] = '\0';
    SendLine(s, resp);
    return true;
}

static void HandleListPresets(SOCKET s) {
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("metro360:\\layouts\\*.xml", &fd);
    if (h == INVALID_HANDLE_VALUE) {
        SendLine(s, "OK 0\n");
        return;
    }
    char names[64][72];
    int count = 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && count < 64) {
            if (IsSafeFileName(fd.cFileName, ".xml")) {
                _snprintf(names[count], sizeof(names[count]) - 1, "%s", fd.cFileName);
                names[count][sizeof(names[count]) - 1] = '\0';
                count++;
            }
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);

    char hdr[48];
    _snprintf(hdr, sizeof(hdr) - 1, "OK %d\n", count);
    hdr[sizeof(hdr) - 1] = '\0';
    if (!SendLine(s, hdr)) return;
    for (int i = 0; i < count; ++i) {
        char ln[80];
        _snprintf(ln, sizeof(ln) - 1, "%s\n", names[i]);
        ln[sizeof(ln) - 1] = '\0';
        if (!SendLine(s, ln)) return;
    }
}

static void HandleClient(SOCKET client) {
    BOOL opt_true = TRUE;
    NetDll_setsockopt(kCallerSysApp, client, SOL_SOCKET, kSoMarkInsecure,
                      reinterpret_cast<const char*>(&opt_true), sizeof(opt_true));
    DWORD timeout_ms = 5000;
    NetDll_setsockopt(kCallerSysApp, client, SOL_SOCKET, SO_RCVTIMEO,
                      reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));
    NetDll_setsockopt(kCallerSysApp, client, SOL_SOCKET, SO_SNDTIMEO,
                      reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));

    if (g_mount) g_mount("metro360:", kPluginDeviceDir);

    char line[kMaxLineLen];
    bool need_reload = false;

    if (RecvLine(client, line, sizeof(line))) {
        if (_stricmp(line, "PING") == 0) {
            char active[72];
            ReadActiveLayout(active, sizeof(active));
            char resp[160];
            _snprintf(resp, sizeof(resp) - 1, "OK METRO360 1 17559 %s\n", active);
            resp[sizeof(resp) - 1] = '\0';
            SendLine(client, resp);
        } else if (_stricmp(line, "GET_HOME") == 0) {
            SendFileResponse(client, kHomePath);
        } else if (_stricmp(line, "GET_LAYOUTS") == 0) {
            SendFileResponse(client, kLayoutsPath);
        } else if (_stricmp(line, "LIST_PRESETS") == 0) {
            HandleListPresets(client);
        } else if (_strnicmp(line, "GET_PRESET ", 11) == 0) {
            const char* name = line + 11;
            if (!IsSafeFileName(name, ".xml")) {
                SendLine(client, "ERR BAD_NAME\n");
            } else {
                char path[160];
                _snprintf(path, sizeof(path) - 1, "%s\\%s", kLayoutsDir, name);
                path[sizeof(path) - 1] = '\0';
                SendFileResponse(client, path);
            }
        } else if (_strnicmp(line, "PUT_HOME ", 9) == 0) {
            DWORD sz = static_cast<DWORD>(strtoul(line + 9, NULL, 10));
            if (ReceiveAndWriteFile(client, kHomePath, sz, true, false)) {
                SyncLog("PUT_HOME ok (%lu B)", static_cast<unsigned long>(sz));
            }
        } else if (_strnicmp(line, "PUT_LAYOUTS ", 12) == 0) {
            DWORD sz = static_cast<DWORD>(strtoul(line + 12, NULL, 10));
            if (ReceiveAndWriteFile(client, kLayoutsPath, sz, true, false)) {
                SyncLog("PUT_LAYOUTS ok (%lu B)", static_cast<unsigned long>(sz));
            }
        } else if (_strnicmp(line, "PUT_LAYOUTS_EN ", 15) == 0) {
            DWORD sz = static_cast<DWORD>(strtoul(line + 15, NULL, 10));
            if (ReceiveAndWriteFile(client, kLayoutsEnPath, sz, true, false)) {
                SyncLog("PUT_LAYOUTS_EN ok (%lu B)", static_cast<unsigned long>(sz));
            }
        } else if (_strnicmp(line, "PUT_PRESET ", 11) == 0) {
            char name[80];
            unsigned long sz = 0;
            if (sscanf(line + 11, "%79s %lu", name, &sz) != 2 || !IsSafeFileName(name, ".xml")) {
                SendLine(client, "ERR BAD_ARGS\n");
            } else {
                CreateDirectoryA(kLayoutsDir, NULL);
                char path[160];
                _snprintf(path, sizeof(path) - 1, "%s\\%s", kLayoutsDir, name);
                path[sizeof(path) - 1] = '\0';
                if (ReceiveAndWriteFile(client, path, static_cast<DWORD>(sz), true, false)) {
                    SyncLog("PUT_PRESET %s (%lu B)", name, sz);
                }
            }
        } else if (_strnicmp(line, "PUT_PREVIEW ", 12) == 0) {
            char name[80];
            unsigned long sz = 0;
            if (sscanf(line + 12, "%79s %lu", name, &sz) != 2 || !IsSafeFileName(name, ".jpg")) {
                SendLine(client, "ERR BAD_ARGS\n");
            } else {
                CreateDirectoryA(kPreviewsDir, NULL);
                char path[160];
                _snprintf(path, sizeof(path) - 1, "%s\\%s", kPreviewsDir, name);
                path[sizeof(path) - 1] = '\0';
                if (ReceiveAndWriteFile(client, path, static_cast<DWORD>(sz), false, true)) {
                    SyncLog("PUT_PREVIEW %s (%lu B)", name, sz);
                }
            }
        } else if (_strnicmp(line, "DEL_PRESET ", 11) == 0) {
            const char* id = line + 11;
            if (!IsSafePresetId(id)) {
                SendLine(client, "ERR BAD_ID\n");
            } else {
                char xp[160], jp[160];
                _snprintf(xp, sizeof(xp) - 1, "%s\\%s.xml", kLayoutsDir, id);
                xp[sizeof(xp) - 1] = '\0';
                _snprintf(jp, sizeof(jp) - 1, "%s\\%s.jpg", kPreviewsDir, id);
                jp[sizeof(jp) - 1] = '\0';
                DeleteFileA(xp);
                DeleteFileA(jp);
                SendLine(client, "OK\n");
                SyncLog("DEL_PRESET %s", id);
            }
        } else if (_strnicmp(line, "APPLY_PRESET ", 13) == 0) {
            const char* name = line + 13;
            if (!IsSafeFileName(name, ".xml")) {
                SendLine(client, "ERR BAD_NAME\n");
            } else {
                char src[160];
                _snprintf(src, sizeof(src) - 1, "%s\\%s", kLayoutsDir, name);
                src[sizeof(src) - 1] = '\0';
                if (!CopyLocalFile(src, kHomePath)) {
                    SendLine(client, "ERR COPY_FAILED\n");
                } else {
                    WriteActiveLayout(name);
                    SendLine(client, "OK\n");
                    SyncLog("APPLY_PRESET %s -> reloading dash.xex", name);
                    need_reload = true;
                }
            }
        } else if (_stricmp(line, "RELOAD") == 0) {
            SendLine(client, "OK\n");
            SyncLog("RELOAD requested -> reloading dash.xex");
            need_reload = true;
        } else if (_stricmp(line, "GET_ACCENT") == 0) {
            char hex[7];
            metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
            char resp[32];
            _snprintf(resp, sizeof(resp) - 1, "OK %s\n", hex);
            resp[sizeof(resp) - 1] = '\0';
            SendLine(client, resp);
        } else if (_strnicmp(line, "PUT_ACCENT ", 11) == 0) {
            char hex_arg[32];
            char mode_arg[16];
            hex_arg[0] = '\0';
            mode_arg[0] = '\0';
            int nargs = sscanf(line + 11, "%31s %15s", hex_arg, mode_arg);
            ULONG rgb = metro360::kDefaultAccentRgb;
            if (nargs < 1 || !metro360::ParseHexRgb(hex_arg, &rgb)) {
                SendLine(client, "ERR BAD_COLOR\n");
            } else if (!metro360::SaveAccentToDisk(rgb)) {
                SendLine(client, "ERR IO_WRITE\n");
            } else {
                char hex[7];
                metro360::FormatHexRgb(rgb, hex);
                char resp[32];
                _snprintf(resp, sizeof(resp) - 1, "OK %s\n", hex);
                resp[sizeof(resp) - 1] = '\0';
                SendLine(client, resp);
                if (nargs >= 2 && _stricmp(mode_arg, "RELOAD") == 0) {
                    SyncLog("PUT_ACCENT %s -> reloading dash.xex", hex);
                    need_reload = true;
                } else {
                    SyncLog("PUT_ACCENT %s", hex);
                }
            }
        } else if (_stricmp(line, "SCAN_MEDIA") == 0) {
            if (g_mount) g_mount("hdd1:", "\\Device\\Harddisk0\\Partition1");
            const int kCap = 96;
            metro360::ScannedMedia* items = static_cast<metro360::ScannedMedia*>(
                malloc(sizeof(metro360::ScannedMedia) * kCap));
            if (!items) {
                SendLine(client, "ERR OOM\n");
            } else {
                int cnt = metro360::ScanMediaItems(items, kCap);
                char hdr[48];
                _snprintf(hdr, sizeof(hdr) - 1, "OK %d\n", cnt);
                hdr[sizeof(hdr) - 1] = '\0';
                if (SendLine(client, hdr)) {
                    for (int i = 0; i < cnt; ++i) {
                        char ln[400];
                        _snprintf(ln, sizeof(ln) - 1, "%s|%s|%s|%s\n",
                                  items[i].kind, items[i].title_id, items[i].title, items[i].launch);
                        ln[sizeof(ln) - 1] = '\0';
                        if (!SendLine(client, ln)) break;
                    }
                }
                SyncLog("SCAN_MEDIA returned %d items", cnt);
                free(items);
            }
        } else if (_stricmp(line, "GET_LIBRARY") == 0) {
            SendFileResponse(client, kLibraryPath);
        } else if (_strnicmp(line, "PUT_LIBRARY ", 12) == 0) {
            DWORD sz = static_cast<DWORD>(strtoul(line + 12, NULL, 10));
            if (ReceiveAndWriteFile(client, kLibraryPath, sz, false, false, true)) {
                SyncLog("PUT_LIBRARY ok (%lu B)", static_cast<unsigned long>(sz));
            }
        } else if (_stricmp(line, "GET_GAMES") == 0) {
            SendFileResponse(client, kMyGamesPath);
        } else if (_strnicmp(line, "PUT_GAMES ", 10) == 0) {
            DWORD sz = static_cast<DWORD>(strtoul(line + 10, NULL, 10));
            if (ReceiveAndWriteFile(client, kMyGamesPath, sz, true, false)) {
                SyncLog("PUT_GAMES ok (%lu B)", static_cast<unsigned long>(sz));
            }
        } else if (_strnicmp(line, "PUT_GAMES_EN ", 13) == 0) {
            DWORD sz = static_cast<DWORD>(strtoul(line + 13, NULL, 10));
            if (ReceiveAndWriteFile(client, kMyGamesEnPath, sz, true, false)) {
                SyncLog("PUT_GAMES_EN ok (%lu B)", static_cast<unsigned long>(sz));
            }
        } else if (_stricmp(line, "GET_APPS") == 0) {
            SendFileResponse(client, kMyAppsPath);
        } else if (_strnicmp(line, "PUT_APPS ", 9) == 0) {
            DWORD sz = static_cast<DWORD>(strtoul(line + 9, NULL, 10));
            if (ReceiveAndWriteFile(client, kMyAppsPath, sz, true, false)) {
                SyncLog("PUT_APPS ok (%lu B)", static_cast<unsigned long>(sz));
            }
        } else if (_strnicmp(line, "PUT_APPS_EN ", 12) == 0) {
            DWORD sz = static_cast<DWORD>(strtoul(line + 12, NULL, 10));
            if (ReceiveAndWriteFile(client, kMyAppsEnPath, sz, true, false)) {
                SyncLog("PUT_APPS_EN ok (%lu B)", static_cast<unsigned long>(sz));
            }
        } else if (_strnicmp(line, "GET_COVER ", 10) == 0) {
            const char* name = line + 10;
            if (!IsSafeFileName(name, ".jpg")) {
                SendLine(client, "ERR BAD_NAME\n");
            } else {
                char path[160];
                _snprintf(path, sizeof(path) - 1, "%s\\%s", kCoversDir, name);
                path[sizeof(path) - 1] = '\0';
                SendFileResponse(client, path);
            }
        } else if (_strnicmp(line, "PUT_COVER ", 10) == 0) {
            char name[80];
            unsigned long sz = 0;
            if (sscanf(line + 10, "%79s %lu", name, &sz) != 2 || !IsSafeFileName(name, ".jpg")) {
                SendLine(client, "ERR BAD_ARGS\n");
            } else {
                CreateDirectoryA(kCoversDir, NULL);
                char path[160];
                _snprintf(path, sizeof(path) - 1, "%s\\%s", kCoversDir, name);
                path[sizeof(path) - 1] = '\0';
                if (ReceiveAndWriteFile(client, path, static_cast<DWORD>(sz), false, true)) {
                    SyncLog("PUT_COVER %s (%lu B)", name, sz);
                }
            }
        } else if (_strnicmp(line, "DEL_COVER ", 10) == 0) {
            const char* name = line + 10;
            if (!IsSafeFileName(name, ".jpg")) {
                SendLine(client, "ERR BAD_NAME\n");
            } else {
                char path[160];
                _snprintf(path, sizeof(path) - 1, "%s\\%s", kCoversDir, name);
                path[sizeof(path) - 1] = '\0';
                DeleteFileA(path);
                SendLine(client, "OK\n");
                SyncLog("DEL_COVER %s", name);
            }
        } else {
            SendLine(client, "ERR UNKNOWN_CMD\n");
        }
    }

    NetDll_closesocket(kCallerSysApp, client);
    if (need_reload) {
        Sleep(150);
        XLaunchNewImage(XLAUNCH_KEYWORD_DASH, 0);
    }
}

static bool InitNetworkStack() {
    XNetStartupParams xnsp;
    memset(&xnsp, 0, sizeof(xnsp));
    xnsp.cfgSizeOfStruct = sizeof(xnsp);
    xnsp.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;

    int xr = NetDll_XNetStartup(kCallerSysApp, &xnsp);
    if (xr != 0) {
        SyncLog("XNetStartup failed: %d", xr);
        return false;
    }

    WSADATA wsa;
    int wr = NetDll_WSAStartup(kCallerSysApp, MAKEWORD(2, 2), &wsa);
    if (wr != 0) {
        SyncLog("WSAStartup failed: %d", wr);
        return false;
    }
    return true;
}

static DWORD WINAPI SyncServerThread(LPVOID) {
    Sleep(3000);
    while (!g_running || *g_running) {
        if (InitNetworkStack()) break;
        Sleep(3000);
    }

    // Wait briefly for ethernet/wifi link so bind works cleanly
    for (int i = 0; i < 20 && (!g_running || *g_running); ++i) {
        if (NetDll_XNetGetEthernetLinkStatus(kCallerSysApp) != 0) break;
        Sleep(500);
    }

    SOCKET tcp_srv = INVALID_SOCKET;
    SOCKET udp_srv = INVALID_SOCKET;
    BOOL opt_true = TRUE;

    while (!g_running || *g_running) {
        if (tcp_srv == INVALID_SOCKET) {
            tcp_srv = NetDll_socket(kCallerSysApp, AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (tcp_srv != INVALID_SOCKET) {
                NetDll_setsockopt(kCallerSysApp, tcp_srv, SOL_SOCKET, kSoMarkInsecure,
                                  reinterpret_cast<const char*>(&opt_true), sizeof(opt_true));
                NetDll_setsockopt(kCallerSysApp, tcp_srv, SOL_SOCKET, SO_REUSEADDR,
                                  reinterpret_cast<const char*>(&opt_true), sizeof(opt_true));
                sockaddr_in addr;
                memset(&addr, 0, sizeof(addr));
                addr.sin_family = AF_INET;
                addr.sin_addr.s_addr = INADDR_ANY;
                addr.sin_port = htons(metro360::kLayoutSyncPort);
                if (NetDll_bind(kCallerSysApp, tcp_srv, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
                    NetDll_listen(kCallerSysApp, tcp_srv, 2) == SOCKET_ERROR) {
                    SyncLog("TCP bind/listen failed: %d", NetDll_WSAGetLastError());
                    NetDll_closesocket(kCallerSysApp, tcp_srv);
                    tcp_srv = INVALID_SOCKET;
                }
            }
        }

        if (udp_srv == INVALID_SOCKET) {
            udp_srv = NetDll_socket(kCallerSysApp, AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (udp_srv != INVALID_SOCKET) {
                NetDll_setsockopt(kCallerSysApp, udp_srv, SOL_SOCKET, kSoMarkInsecure,
                                  reinterpret_cast<const char*>(&opt_true), sizeof(opt_true));
                NetDll_setsockopt(kCallerSysApp, udp_srv, SOL_SOCKET, SO_BROADCAST,
                                  reinterpret_cast<const char*>(&opt_true), sizeof(opt_true));
                NetDll_setsockopt(kCallerSysApp, udp_srv, SOL_SOCKET, SO_REUSEADDR,
                                  reinterpret_cast<const char*>(&opt_true), sizeof(opt_true));
                sockaddr_in uaddr;
                memset(&uaddr, 0, sizeof(uaddr));
                uaddr.sin_family = AF_INET;
                uaddr.sin_addr.s_addr = INADDR_ANY;
                uaddr.sin_port = htons(metro360::kLayoutSyncPort);
                if (NetDll_bind(kCallerSysApp, udp_srv, reinterpret_cast<const sockaddr*>(&uaddr), sizeof(uaddr)) == SOCKET_ERROR) {
                    SyncLog("UDP bind failed: %d", NetDll_WSAGetLastError());
                    NetDll_closesocket(kCallerSysApp, udp_srv);
                    udp_srv = INVALID_SOCKET;
                }
            }
        }

        if (tcp_srv != INVALID_SOCKET && udp_srv != INVALID_SOCKET) break;
        Sleep(2000);
    }

    if (tcp_srv == INVALID_SOCKET || udp_srv == INVALID_SOCKET) {
        if (tcp_srv != INVALID_SOCKET) NetDll_closesocket(kCallerSysApp, tcp_srv);
        if (udp_srv != INVALID_SOCKET) NetDll_closesocket(kCallerSysApp, udp_srv);
        return 0;
    }

    SyncLog("LayoutSync server listening on TCP/UDP %u", static_cast<unsigned>(metro360::kLayoutSyncPort));

    while (!g_running || *g_running) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(tcp_srv, &rfds);
        FD_SET(udp_srv, &rfds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 250000;

        int ready = NetDll_select(kCallerSysApp, 0, &rfds, NULL, NULL, &tv);
        if (ready <= 0) continue;

        bool udp_ready = false;
        bool tcp_ready = false;
        for (u_int i = 0; i < rfds.fd_count; ++i) {
            if (rfds.fd_array[i] == udp_srv) udp_ready = true;
            if (rfds.fd_array[i] == tcp_srv) tcp_ready = true;
        }

        if (udp_ready) {
            char dbuf[128];
            sockaddr_in peer;
            int plen = sizeof(peer);
            int n = NetDll_recvfrom(kCallerSysApp, udp_srv, dbuf, sizeof(dbuf) - 1, 0,
                                    reinterpret_cast<sockaddr*>(&peer), &plen);
            if (n > 0) {
                dbuf[n] = '\0';
                if (strncmp(dbuf, "METRO360_DISCOVER", 17) == 0) {
                    char active[72];
                    ReadActiveLayout(active, sizeof(active));
                    char hex[7];
                    metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
                    char reply[200];
                    _snprintf(reply, sizeof(reply) - 1,
                              "METRO360_HELLO|ver=1|build=17559|active=%s|accent=%s|port=%u\n",
                              active, hex, static_cast<unsigned>(metro360::kLayoutSyncPort));
                    reply[sizeof(reply) - 1] = '\0';
                    NetDll_sendto(kCallerSysApp, udp_srv, reply, static_cast<int>(strlen(reply)), 0,
                                  reinterpret_cast<const sockaddr*>(&peer), plen);
                }
            }
        }

        if (tcp_ready) {
            sockaddr_in peer;
            int plen = sizeof(peer);
            SOCKET client = NetDll_accept(kCallerSysApp, tcp_srv, reinterpret_cast<sockaddr*>(&peer), &plen);
            if (client != INVALID_SOCKET) {
                HandleClient(client);
            }
        }
    }

    NetDll_closesocket(kCallerSysApp, tcp_srv);
    NetDll_closesocket(kCallerSysApp, udp_srv);
    return 0;
}

}  // namespace

namespace metro360 {

void StartLayoutSyncServer(volatile LONG* running_flag, LogFn log_fn, MountFn mount_fn) {
    g_running = running_flag;
    g_log     = log_fn;
    g_mount   = mount_fn;

    HANDLE hThread = NULL;
    DWORD tid = 0;
    ExCreateThread(&hThread, 0x10000, &tid, NULL, SyncServerThread, NULL, 0x02);
    if (hThread) {
        CloseHandle(hThread);
    }
}

}  // namespace metro360
