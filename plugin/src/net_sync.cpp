// metro360-redux - Sandboxed layout-only LAN sync server (TCP/UDP 36088).
//
// Zero XBDM / zero Microsoft XDK / zero float / zero newlib.

#include "net_sync.h"
#include "kernel_ext.h"
#include "nt_io.h"
#include "accent.h"
#include "library_scan.h"
#include "library_inject.h"

namespace {

enum {
    kCallerSysApp    = 2,       // XNCALLER_SYSAPP
    kAfInet          = 2,
    kSockStream      = 1,
    kSockDgram       = 2,
    kIpProtoTcp      = 6,
    kIpProtoUdp      = 17,
    kSolSocket       = 0xFFFF,
    kSoReuseAddr     = 0x0004,
    kSoBroadcast     = 0x0020,
    kSoSndTimeo      = 0x1005,
    kSoRcvTimeo      = 0x1006,
    kSoMarkInsecure  = 0x5801,  // SO_MARKINSECURE (allow plain LAN TCP/UDP)
    kMaxXmlBytes     = 262144,  // 256 KB
    kMaxPreviewBytes = 524288,  // 512 KB
    kMaxLineLen      = 512,
};

struct M360SockAddrIn {
    uint16_t sin_family;
    uint16_t sin_port;   // big-endian native on Xbox 360 PPC
    uint32_t sin_addr;
    uint8_t  sin_zero[8];
};

const char* const kPluginDeviceDir  = "\\Device\\Harddisk0\\Partition1\\Plugins\\metro360";
const char* const kHomePath         = "metro360:\\dashhome.xml";
const char* const kLayoutsPath      = "metro360:\\layouts.xml";
const char* const kLayoutsEnPath    = "metro360:\\layouts_en.xml";
const char* const kLayoutsDir       = "metro360:\\layouts";
const char* const kPreviewsDir      = "metro360:\\previews";
const char* const kCoversDir        = "metro360:\\covers";
const char* const kLibraryPath      = "metro360:\\library.json";
const char* const kActiveLayoutPath = "metro360:\\active_layout.txt";

static volatile int32_t* g_running = 0;
static metro360::LogFn   g_log     = 0;
static metro360::MountFn g_mount   = 0;

static void SyncLog(const char* fmt, ...) {
    if (!g_log) return;
    char buf[400];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(buf, static_cast<uint32_t>(sizeof(buf) - 1), fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    g_log("[sync] %s", buf);
}

static bool IsSafeFileName(const char* name, const char* ext) {
    if (!name || !ext) return false;
    const size_t len = strlen(name);
    const size_t elen = strlen(ext);
    if (len <= elen || len > 64) return false;
    if (PluginStricmp(name + len - elen, ext) != 0) return false;
    if (strstr(name, "..") != 0) return false;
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
    PluginSnprintf(out, out_size, "grid4x2.xml");
    HANDLE h = metro360::NtOpenRead(kActiveLayoutPath);
    if (!h) return;
    char tmp[80];
    uint32_t got = 0;
    if (metro360::NtReadBytes(h, tmp, sizeof(tmp) - 1, &got) && got > 0) {
        tmp[got] = '\0';
        for (size_t i = 0; i < got; ++i) {
            if (tmp[i] == '\r' || tmp[i] == '\n' || tmp[i] == ' ' || tmp[i] == '|') {
                tmp[i] = '\0';
                break;
            }
        }
        if (IsSafeFileName(tmp, ".xml")) {
            PluginSnprintf(out, out_size, "%s", tmp);
        }
    }
    NtClose(h);
}

static void WriteActiveLayout(const char* fname) {
    metro360::NtWriteAtomic(kActiveLayoutPath, fname, static_cast<uint32_t>(strlen(fname)));
}

static bool CopyLocalFile(const char* src_path, const char* dst_path) {
    HANDLE hSrc = metro360::NtOpenRead(src_path);
    if (!hSrc) return false;
    uint32_t sz = 0;
    if (!metro360::NtGetFileSize(hSrc, &sz) || sz == 0 || sz > kMaxXmlBytes) {
        NtClose(hSrc);
        return false;
    }
    char* buf = static_cast<char*>(SysAlloc(sz));
    if (!buf) {
        NtClose(hSrc);
        return false;
    }
    uint32_t got = 0;
    bool rok = metro360::NtReadBytes(hSrc, buf, sz, &got) && (got == sz);
    NtClose(hSrc);
    bool ok = false;
    if (rok) {
        ok = metro360::NtWriteAtomic(dst_path, buf, sz);
    }
    SysFree(buf);
    return ok;
}

static bool SendAll(int32_t s, const char* data, int32_t len) {
    int32_t sent = 0;
    while (sent < len) {
        int32_t n = NetDll_send(kCallerSysApp, s, data + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

static bool SendLine(int32_t s, const char* line) {
    return SendAll(s, line, static_cast<int32_t>(strlen(line)));
}

static bool RecvExact(int32_t s, char* buf, int32_t len) {
    int32_t got = 0;
    while (got < len) {
        int32_t n = NetDll_recv(kCallerSysApp, s, buf + got, len - got, 0);
        if (n <= 0) return false;
        got += n;
    }
    return true;
}

static bool RecvLine(int32_t s, char* out, int32_t max_len) {
    int32_t pos = 0;
    while (pos + 1 < max_len) {
        char ch = 0;
        int32_t n = NetDll_recv(kCallerSysApp, s, &ch, 1, 0);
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

static void SendFileResponse(int32_t s, const char* path) {
    HANDLE h = metro360::NtOpenRead(path);
    if (!h) {
        SendLine(s, "ERR NOT_FOUND\n");
        return;
    }
    uint32_t sz = 0;
    if (!metro360::NtGetFileSize(h, &sz) || sz > kMaxPreviewBytes) {
        NtClose(h);
        SendLine(s, "ERR BAD_SIZE\n");
        return;
    }
    char hdr[64];
    PluginSnprintf(hdr, sizeof(hdr), "OK %u\n", sz);
    if (!SendLine(s, hdr)) {
        NtClose(h);
        return;
    }
    char buf[4096];
    uint32_t rem = sz;
    while (rem > 0) {
        uint32_t want = (rem > sizeof(buf)) ? static_cast<uint32_t>(sizeof(buf)) : rem;
        uint32_t got = 0;
        if (!metro360::NtReadBytes(h, buf, want, &got) || got == 0) break;
        if (!SendAll(s, buf, static_cast<int32_t>(got))) break;
        rem -= got;
    }
    NtClose(h);
}

static bool ReceiveAndWriteFile(int32_t s, const char* target_path, uint32_t size, bool expect_xml, bool expect_jpeg, bool expect_json = false) {
    const uint32_t max_sz = expect_jpeg ? static_cast<uint32_t>(kMaxPreviewBytes) : static_cast<uint32_t>(kMaxXmlBytes);
    if (size == 0 || size > max_sz) {
        SendLine(s, "ERR BAD_SIZE\n");
        return false;
    }

    char* data = static_cast<char*>(SysAlloc(size + 1));
    if (!data) {
        SendLine(s, "ERR OOM\n");
        return false;
    }
    if (!RecvExact(s, data, static_cast<int32_t>(size))) {
        SysFree(data);
        return false;
    }
    data[size] = '\0';

    if (expect_xml && strstr(data, "<manifest") == 0) {
        SysFree(data);
        SendLine(s, "ERR INVALID_XML\n");
        return false;
    }
    if (expect_json) {
        const char* p = data;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (*p != '{' && *p != '[') {
            SysFree(data);
            SendLine(s, "ERR INVALID_JSON\n");
            return false;
        }
    }
    if (expect_jpeg) {
        const uint8_t* u = reinterpret_cast<const uint8_t*>(data);
        if (size < 4 || u[0] != 0xFFu || u[1] != 0xD8u) {
            SysFree(data);
            SendLine(s, "ERR INVALID_JPEG\n");
            return false;
        }
    }

    bool ok = metro360::NtWriteAtomic(target_path, data, size);
    SysFree(data);
    if (!ok) {
        SendLine(s, "ERR IO_WRITE\n");
        return false;
    }

    char resp[64];
    PluginSnprintf(resp, sizeof(resp), "OK %u\n", size);
    SendLine(s, resp);
    return true;
}

static void HandleListPresets(int32_t s) {
    metro360::NtDirIter it;
    if (!metro360::NtDirOpen(&it, kLayoutsDir)) {
        SendLine(s, "OK 0\n");
        return;
    }
    char names[64][72];
    int count = 0;
    metro360::NtDirEntry ent;
    while (metro360::NtDirNext(&it, &ent) && count < 64) {
        if ((ent.attributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && IsSafeFileName(ent.name, ".xml")) {
            PluginSnprintf(names[count], sizeof(names[count]), "%s", ent.name);
            count++;
        }
    }
    metro360::NtDirClose(&it);

    char hdr[48];
    PluginSnprintf(hdr, sizeof(hdr), "OK %d\n", count);
    if (!SendLine(s, hdr)) return;
    for (int i = 0; i < count; ++i) {
        char ln[80];
        PluginSnprintf(ln, sizeof(ln), "%s\n", names[i]);
        if (!SendLine(s, ln)) return;
    }
}

static void HandleClient(int32_t client) {
    uint32_t opt_true = 1;
    NetDll_setsockopt(kCallerSysApp, client, kSolSocket, kSoMarkInsecure, &opt_true, sizeof(opt_true));
    uint32_t timeout_ms = 5000;
    NetDll_setsockopt(kCallerSysApp, client, kSolSocket, kSoRcvTimeo, &timeout_ms, sizeof(timeout_ms));
    NetDll_setsockopt(kCallerSysApp, client, kSolSocket, kSoSndTimeo, &timeout_ms, sizeof(timeout_ms));

    if (g_mount) g_mount("metro360:", kPluginDeviceDir);

    char line[kMaxLineLen];
    bool need_reload = false;

    if (RecvLine(client, line, sizeof(line))) {
        if (PluginStricmp(line, "PING") == 0) {
            char active[72];
            ReadActiveLayout(active, sizeof(active));
            char resp[160];
            PluginSnprintf(resp, sizeof(resp), "OK METRO360 1 17559 %s\n", active);
            SendLine(client, resp);
        } else if (PluginStricmp(line, "GET_HOME") == 0) {
            SendFileResponse(client, kHomePath);
        } else if (PluginStricmp(line, "GET_LAYOUTS") == 0) {
            SendFileResponse(client, kLayoutsPath);
        } else if (PluginStricmp(line, "LIST_PRESETS") == 0) {
            HandleListPresets(client);
        } else if (PluginStrnicmp(line, "GET_PRESET ", 11) == 0) {
            const char* name = line + 11;
            if (!IsSafeFileName(name, ".xml")) {
                SendLine(client, "ERR BAD_NAME\n");
            } else {
                char path[160];
                PluginSnprintf(path, sizeof(path), "%s\\%s", kLayoutsDir, name);
                SendFileResponse(client, path);
            }
        } else if (PluginStrnicmp(line, "PUT_HOME ", 9) == 0) {
            uint32_t sz = static_cast<uint32_t>(strtoul(line + 9, 0, 10));
            if (ReceiveAndWriteFile(client, kHomePath, sz, true, false)) {
                SyncLog("PUT_HOME ok (%u B)", sz);
            }
        } else if (PluginStrnicmp(line, "PUT_LAYOUTS ", 12) == 0) {
            uint32_t sz = static_cast<uint32_t>(strtoul(line + 12, 0, 10));
            if (ReceiveAndWriteFile(client, kLayoutsPath, sz, true, false)) {
                SyncLog("PUT_LAYOUTS ok (%u B)", sz);
            }
        } else if (PluginStrnicmp(line, "PUT_LAYOUTS_EN ", 15) == 0) {
            uint32_t sz = static_cast<uint32_t>(strtoul(line + 15, 0, 10));
            if (ReceiveAndWriteFile(client, kLayoutsEnPath, sz, true, false)) {
                SyncLog("PUT_LAYOUTS_EN ok (%u B)", sz);
            }
        } else if (PluginStrnicmp(line, "PUT_PRESET ", 11) == 0) {
            char name[80];
            uint32_t sz = 0;
            if (!ParseNameAndUlong(line + 11, name, sizeof(name), &sz) || !IsSafeFileName(name, ".xml")) {
                SendLine(client, "ERR BAD_ARGS\n");
            } else {
                metro360::NtCreateDir(kLayoutsDir);
                char path[160];
                PluginSnprintf(path, sizeof(path), "%s\\%s", kLayoutsDir, name);
                if (ReceiveAndWriteFile(client, path, sz, true, false)) {
                    SyncLog("PUT_PRESET %s (%u B)", name, sz);
                }
            }
        } else if (PluginStrnicmp(line, "PUT_PREVIEW ", 12) == 0) {
            char name[80];
            uint32_t sz = 0;
            if (!ParseNameAndUlong(line + 12, name, sizeof(name), &sz) || !IsSafeFileName(name, ".jpg")) {
                SendLine(client, "ERR BAD_ARGS\n");
            } else {
                metro360::NtCreateDir(kPreviewsDir);
                char path[160];
                PluginSnprintf(path, sizeof(path), "%s\\%s", kPreviewsDir, name);
                if (ReceiveAndWriteFile(client, path, sz, false, true)) {
                    SyncLog("PUT_PREVIEW %s (%u B)", name, sz);
                }
            }
        } else if (PluginStrnicmp(line, "DEL_PRESET ", 11) == 0) {
            const char* id = line + 11;
            if (!IsSafePresetId(id)) {
                SendLine(client, "ERR BAD_ID\n");
            } else {
                char xp[160], jp[160];
                PluginSnprintf(xp, sizeof(xp), "%s\\%s.xml", kLayoutsDir, id);
                PluginSnprintf(jp, sizeof(jp), "%s\\%s.jpg", kPreviewsDir, id);
                metro360::NtDeleteFile(xp);
                metro360::NtDeleteFile(jp);
                SendLine(client, "OK\n");
                SyncLog("DEL_PRESET %s", id);
            }
        } else if (PluginStrnicmp(line, "APPLY_PRESET ", 13) == 0) {
            const char* name = line + 13;
            if (!IsSafeFileName(name, ".xml")) {
                SendLine(client, "ERR BAD_NAME\n");
            } else {
                char src[160];
                PluginSnprintf(src, sizeof(src), "%s\\%s", kLayoutsDir, name);
                if (!CopyLocalFile(src, kHomePath)) {
                    SendLine(client, "ERR COPY_FAILED\n");
                } else {
                    WriteActiveLayout(name);
                    SendLine(client, "OK\n");
                    SyncLog("APPLY_PRESET %s -> reloading dash.xex", name);
                    need_reload = true;
                }
            }
        } else if (PluginStricmp(line, "RELOAD") == 0) {
            SendLine(client, "OK\n");
            SyncLog("RELOAD requested -> reloading dash.xex");
            need_reload = true;
        } else if (PluginStricmp(line, "GET_ACCENT") == 0) {
            metro360::LoadAccentFromDisk();
            char hex[7];
            metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
            char resp[32];
            PluginSnprintf(resp, sizeof(resp), "OK %s\n", hex);
            SendLine(client, resp);
        } else if (PluginStrnicmp(line, "PUT_ACCENT ", 11) == 0) {
            char hex_arg[32];
            char mode_arg[16];
            int nargs = ParseTwoTokens(line + 11, hex_arg, sizeof(hex_arg), mode_arg, sizeof(mode_arg));
            uint32_t rgb = metro360::kDefaultAccentRgb;
            if (nargs < 1 || !metro360::ParseHexRgb(hex_arg, &rgb)) {
                SendLine(client, "ERR BAD_COLOR\n");
            } else if (!metro360::SaveAccentToDisk(rgb)) {
                SendLine(client, "ERR IO_WRITE\n");
            } else {
                char hex[7];
                metro360::FormatHexRgb(rgb, hex);
                char resp[32];
                PluginSnprintf(resp, sizeof(resp), "OK %s\n", hex);
                SendLine(client, resp);
                if (nargs >= 2 && PluginStricmp(mode_arg, "RELOAD") == 0) {
                    SyncLog("PUT_ACCENT %s -> reloading dash.xex", hex);
                    need_reload = true;
                } else {
                    SyncLog("PUT_ACCENT %s", hex);
                }
            }
        } else if (PluginStricmp(line, "SCAN_MEDIA") == 0) {
            if (g_mount) g_mount("hdd1:", "\\Device\\Harddisk0\\Partition1");
            const int kCap = 96;
            metro360::ScannedMedia* items = static_cast<metro360::ScannedMedia*>(
                SysAlloc(sizeof(metro360::ScannedMedia) * kCap));
            if (!items) {
                SendLine(client, "ERR OOM\n");
            } else {
                int cnt = metro360::ScanMediaItems(items, kCap);
                char hdr[48];
                PluginSnprintf(hdr, sizeof(hdr), "OK %d\n", cnt);
                if (SendLine(client, hdr)) {
                    for (int i = 0; i < cnt; ++i) {
                        char ln[400];
                        PluginSnprintf(ln, sizeof(ln), "%s|%s|%s|%s\n",
                                       items[i].kind, items[i].title_id, items[i].title, items[i].launch);
                        if (!SendLine(client, ln)) break;
                    }
                }
                SyncLog("SCAN_MEDIA returned %d items", cnt);
                SysFree(items);
            }
        } else if (PluginStricmp(line, "GET_LIBRARY") == 0) {
            SendFileResponse(client, kLibraryPath);
        } else if (PluginStrnicmp(line, "PUT_LIBRARY ", 12) == 0) {
            uint32_t sz = static_cast<uint32_t>(strtoul(line + 12, 0, 10));
            if (ReceiveAndWriteFile(client, kLibraryPath, sz, false, false, true)) {
                metro360::MarkLibraryDirty();
                int cnt = metro360::LoadLibraryFromDisk(true);
                SyncLog("PUT_LIBRARY ok (%u B, loaded=%d)", sz, cnt);
            }
        } else if (PluginStrnicmp(line, "GET_COVER ", 10) == 0) {
            const char* name = line + 10;
            if (!IsSafeFileName(name, ".jpg")) {
                SendLine(client, "ERR BAD_NAME\n");
            } else {
                char path[160];
                PluginSnprintf(path, sizeof(path), "%s\\%s", kCoversDir, name);
                SendFileResponse(client, path);
            }
        } else if (PluginStrnicmp(line, "PUT_COVER ", 10) == 0) {
            char name[80];
            uint32_t sz = 0;
            if (!ParseNameAndUlong(line + 10, name, sizeof(name), &sz) || !IsSafeFileName(name, ".jpg")) {
                SendLine(client, "ERR BAD_ARGS\n");
            } else {
                metro360::NtCreateDir(kCoversDir);
                char path[160];
                PluginSnprintf(path, sizeof(path), "%s\\%s", kCoversDir, name);
                if (ReceiveAndWriteFile(client, path, sz, false, true)) {
                    SyncLog("PUT_COVER %s (%u B)", name, sz);
                }
            }
        } else if (PluginStrnicmp(line, "DEL_COVER ", 10) == 0) {
            const char* name = line + 10;
            if (!IsSafeFileName(name, ".jpg")) {
                SendLine(client, "ERR BAD_NAME\n");
            } else {
                char path[160];
                PluginSnprintf(path, sizeof(path), "%s\\%s", kCoversDir, name);
                metro360::NtDeleteFile(path);
                SendLine(client, "OK\n");
                SyncLog("DEL_COVER %s", name);
            }
        } else {
            SendLine(client, "ERR UNKNOWN_CMD\n");
        }
    }

    NetDll_closesocket(kCallerSysApp, client);
    if (need_reload) {
        PluginSleepMs(150);
        XamLoaderLaunchTitle("", 0);
    }
}

static bool InitNetworkStack() {
    uint8_t xnsp[13];
    memset(xnsp, 0, sizeof(xnsp));
    xnsp[0] = sizeof(xnsp);
    xnsp[1] = 1;  // XNET_STARTUP_BYPASS_SECURITY

    int32_t xr = NetDll_XNetStartup(kCallerSysApp, xnsp);
    if (xr != 0) {
        SyncLog("XNetStartup failed: %d", xr);
        return false;
    }

    uint8_t wsa[400];
    memset(wsa, 0, sizeof(wsa));
    int32_t wr = NetDll_WSAStartup(kCallerSysApp, 0x0202u, wsa);
    if (wr != 0) {
        SyncLog("WSAStartup failed: %d", wr);
        return false;
    }
    return true;
}

static uint32_t SyncServerThread(void*) {
    PluginSleepMs(3000);
    while (!g_running || *g_running) {
        if (InitNetworkStack()) break;
        PluginSleepMs(3000);
    }

    for (int i = 0; i < 20 && (!g_running || *g_running); ++i) {
        if (NetDll_XNetGetEthernetLinkStatus(kCallerSysApp) != 0) break;
        PluginSleepMs(500);
    }

    int32_t tcp_srv = -1;
    int32_t udp_srv = -1;
    uint32_t opt_true = 1;

    while (!g_running || *g_running) {
        if (tcp_srv < 0) {
            tcp_srv = NetDll_socket(kCallerSysApp, kAfInet, kSockStream, kIpProtoTcp);
            if (tcp_srv >= 0) {
                NetDll_setsockopt(kCallerSysApp, tcp_srv, kSolSocket, kSoMarkInsecure, &opt_true, sizeof(opt_true));
                NetDll_setsockopt(kCallerSysApp, tcp_srv, kSolSocket, kSoReuseAddr, &opt_true, sizeof(opt_true));
                M360SockAddrIn addr;
                memset(&addr, 0, sizeof(addr));
                addr.sin_family = kAfInet;
                addr.sin_addr = 0;
                addr.sin_port = metro360::kLayoutSyncPort;  // big-endian PPC
                if (NetDll_bind(kCallerSysApp, tcp_srv, &addr, sizeof(addr)) < 0 ||
                    NetDll_listen(kCallerSysApp, tcp_srv, 2) < 0) {
                    SyncLog("TCP bind/listen failed: %d", NetDll_WSAGetLastError());
                    NetDll_closesocket(kCallerSysApp, tcp_srv);
                    tcp_srv = -1;
                }
            }
        }

        if (udp_srv < 0) {
            udp_srv = NetDll_socket(kCallerSysApp, kAfInet, kSockDgram, kIpProtoUdp);
            if (udp_srv >= 0) {
                NetDll_setsockopt(kCallerSysApp, udp_srv, kSolSocket, kSoMarkInsecure, &opt_true, sizeof(opt_true));
                NetDll_setsockopt(kCallerSysApp, udp_srv, kSolSocket, kSoBroadcast, &opt_true, sizeof(opt_true));
                NetDll_setsockopt(kCallerSysApp, udp_srv, kSolSocket, kSoReuseAddr, &opt_true, sizeof(opt_true));
                M360SockAddrIn uaddr;
                memset(&uaddr, 0, sizeof(uaddr));
                uaddr.sin_family = kAfInet;
                uaddr.sin_addr = 0;
                uaddr.sin_port = metro360::kLayoutSyncPort;  // big-endian PPC
                if (NetDll_bind(kCallerSysApp, udp_srv, &uaddr, sizeof(uaddr)) < 0) {
                    SyncLog("UDP bind failed: %d", NetDll_WSAGetLastError());
                    NetDll_closesocket(kCallerSysApp, udp_srv);
                    udp_srv = -1;
                }
            }
        }

        if (tcp_srv >= 0 && udp_srv >= 0) break;
        PluginSleepMs(2000);
    }

    if (tcp_srv < 0 || udp_srv < 0) {
        if (tcp_srv >= 0) NetDll_closesocket(kCallerSysApp, tcp_srv);
        if (udp_srv >= 0) NetDll_closesocket(kCallerSysApp, udp_srv);
        return 0;
    }

    SyncLog("LayoutSync server listening on TCP/UDP %u", static_cast<unsigned>(metro360::kLayoutSyncPort));

    while (!g_running || *g_running) {
        WSA_FD_SET rfds;
        memset(&rfds, 0, sizeof(rfds));
        rfds.count = 2;
        rfds.sockets[0] = tcp_srv;
        rfds.sockets[1] = udp_srv;
        WSA_TIMEVAL tv = { 0, 250000 };

        int32_t ready = NetDll_select(kCallerSysApp, 0, &rfds, 0, 0, &tv);
        if (ready <= 0) continue;

        bool udp_ready = false;
        bool tcp_ready = false;
        for (uint32_t i = 0; i < rfds.count && i < WSA_FD_SET_SOCKETS; ++i) {
            if (rfds.sockets[i] == udp_srv) udp_ready = true;
            if (rfds.sockets[i] == tcp_srv) tcp_ready = true;
        }

        if (udp_ready) {
            char dbuf[128];
            M360SockAddrIn peer;
            memset(&peer, 0, sizeof(peer));
            int32_t plen = sizeof(peer);
            int32_t n = NetDll_recvfrom(kCallerSysApp, udp_srv, dbuf, sizeof(dbuf) - 1, 0, &peer, &plen);
            if (n > 0) {
                dbuf[n] = '\0';
                if (strncmp(dbuf, "METRO360_DISCOVER", 17) == 0) {
                    char active[72];
                    ReadActiveLayout(active, sizeof(active));
                    char hex[7];
                    metro360::LoadAccentFromDisk();
                    metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
                    char reply[200];
                    PluginSnprintf(reply, sizeof(reply),
                                   "METRO360_HELLO|ver=1|build=17559|active=%s|accent=%s|port=%u\n",
                                   active, hex, static_cast<unsigned>(metro360::kLayoutSyncPort));
                    NetDll_sendto(kCallerSysApp, udp_srv, reply, static_cast<int32_t>(strlen(reply)), 0, &peer, plen);
                }
            }
        }

        if (tcp_ready) {
            M360SockAddrIn peer;
            memset(&peer, 0, sizeof(peer));
            int32_t plen = sizeof(peer);
            int32_t client = NetDll_accept(kCallerSysApp, tcp_srv, &peer, &plen);
            if (client >= 0) {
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

void StartLayoutSyncServer(volatile int32_t* running_flag, LogFn log_fn, MountFn mount_fn) {
    g_running = running_flag;
    g_log     = log_fn;
    g_mount   = mount_fn;

    HANDLE hThread = 0;
    uint32_t tid = 0;
    const uint32_t flags = 0x2u | (1u << 2) << 24;  // system thread on hw thread 2
    NTSTATUS st = ExCreateThread(&hThread, 0x10000u, &tid, 0, reinterpret_cast<void*>(SyncServerThread), 0, flags);
    if (NT_SUCCESS(st) && hThread) {
        NtClose(hThread);
    }
}

}  // namespace metro360
