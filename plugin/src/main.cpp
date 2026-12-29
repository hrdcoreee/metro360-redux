// metro360-redux - DashLaunch system plugin for stock dash.xex (2.0.17559.0)
//
// Stage 1:
// - Redirects epix://dashhome-offline.xml (and dashhome.xml) to file://metro360:/dashhome.xml
//   so ads and "Connect to Live" tiles are removed without touching flash/NAND.
// - Rewrites metro360:// URIs to file://metro360:/ so native Metro Store manifests/assets load from HDD.
// - Unlocks EcNavToLocalEpixManifest (0x19) and EcLaunchLocalTitle (0x1B) in RAM.
// - Logs Epix manifest loads and EpixCmd invocations to DbgPrint and metro360:\metro360.log.

#include <xtl.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>

#include "kernel_ext.h"
#include "ppc_hook.h"
#include "net_sync.h"
#include "loc_xml.h"
#include "accent.h"

namespace metro360 {
volatile ULONG g_accent_rgb      = kDefaultAccentRgb;
volatile LONG  g_accent_enabled  = 0;
volatile float g_accent_target_h = 120.0f;
volatile float g_accent_s_scale  = 1.0f;
volatile float g_accent_v_scale  = 1.0f;
}  // namespace metro360

namespace {

const WORD  kTargetBuild       = 17559;
const DWORD kHalRebootRoutine  = 0x1u;  // FIRMWARE_REENTRY::HalRebootRoutine

// Verified addresses in dash.xex 2.0.17559.0 (base 0x92000000)
const ULONG kAddrXuiLoadFull       = 0x92201290u;
const ULONG kAddrExecEpix          = 0x92323FF0u;
const ULONG kAddrNavLocalGate      = 0x92324328u;  // bne 0x923242FC -> b 0x923242FC
const ULONG kAddrLaunchLocGate     = 0x923232D0u;  // beq 0x92323468 -> nop

const ULONG kAddrDashSolidBrush    = 0x9221D210u;
const ULONG kAddrDashGradBrush     = 0x92220260u;
const ULONG kAddrDashColorFactor   = 0x9221B0D8u;
const ULONG kAddrDashPngLoader1    = 0x92880658u;
const ULONG kAddrDashPngLoader2    = 0x9226E848u;

// Verified addresses in xam.xex 2.0.17559.0 (base 0x815F0000) — powers Xbox Guide / HUD / system blades
const ULONG kAddrXamSolidBrush     = 0x8177DF20u;
const ULONG kAddrXamGradBrush      = 0x81781458u;
const ULONG kAddrXamColorFactor    = 0x8177BEF0u;
const ULONG kAddrXamPngLoader      = 0x817851B8u;

const DWORD kFmtLinA8R8G8B8        = 0x18280086u;

struct MetroGradientStop {
    DWORD dwColor;
    float fPos;
};

struct MetroImageInfo {
    UINT  Width;
    UINT  Height;
    UINT  Depth;
    UINT  MipLevels;
    UINT  ImageFileFormat;
    DWORD Format;
    DWORD ResourceType;
};

const ULONG kExpXuiLoadFull[4] = {
    0x7D8802A6u,  // mflr r12
    0x4BF97985u,  // bl 0x92198C18
    0x9421FF40u,  // stwu r1, -192(r1)
    0x3D609299u   // lis r11, -28007
};

const ULONG kExpExecEpix[4] = {
    0x7D8802A6u,  // mflr r12
    0x4BE74C2Du,  // bl 0x92198C20
    0x9421FC50u,  // stwu r1, -944(r1)
    0x7C7C1B78u   // mr r28, r3
};

const ULONG kExpDashSolidBrush[4]  = { 0x7D8802A6u, 0x4BF7BA19u, 0x9421FF90u, 0x3BE00000u };
const ULONG kExpDashGradBrush[4]   = { 0x7D8802A6u, 0x4BF789BDu, 0x9421FF70u, 0x3FC09299u };
const ULONG kExpDashColorFactor[4] = { 0x7D8802A6u, 0x9181FFF8u, 0x9421FFA0u, 0x81630120u };
const ULONG kExpDashPngLoader1[4]  = { 0x7D8802A6u, 0x4B9185C9u, 0x9421FF70u, 0x3BE00000u };
const ULONG kExpDashPngLoader2[4]  = { 0x7D8802A6u, 0x4BF2A3D9u, 0x9421FF70u, 0x3BE00000u };

const ULONG kExpXamSolidBrush[4]   = { 0x7D8802A6u, 0x4BFAF4A9u, 0x9421FF90u, 0x3BE00000u };
const ULONG kExpXamGradBrush[4]    = { 0x7D8802A6u, 0x4BFABF65u, 0x9421FF70u, 0x3FC081ACu };
const ULONG kExpXamColorFactor[4]  = { 0x7D8802A6u, 0x9181FFF8u, 0x9421FFA0u, 0x81630120u };
const ULONG kExpXamPngLoader[4]    = { 0x7D8802A6u, 0x4BFA8209u, 0x9421FF70u, 0x3BE00000u };

const ULONG kExpNavLocalGate   = 0x4082FFD4u;
const ULONG kPatNavLocalGate   = 0x4BFFFFD4u;  // b -0x2C (unconditional jump to 0x923242FC)

const ULONG kExpLaunchLocGate  = 0x41820198u;
const ULONG kPatLaunchLocGate  = 0x60000000u;  // nop

const char* kPluginDeviceDir   = "\\Device\\Harddisk0\\Partition1\\Plugins\\metro360";
const char* kHddRootDevice     = "\\Device\\Harddisk0\\Partition1";
const char* kUsb0RootDevice    = "\\Device\\Mass0";
const char* kLogPath           = "metro360:\\metro360.log";
const char* kCustomHomePath    = "metro360:\\dashhome.xml";
const char* kActiveLayoutPath  = "metro360:\\active_layout.txt";

typedef LONG (*XuiLoadFullFn)(LPCWSTR uri, void* out_ptr, DWORD arg3);
typedef LONG (*ExecEpixFn)(void* self, void* params, DWORD cmd_id, DWORD arg4, DWORD arg5);
typedef LONG (*XuiCreateSolidBrushFn)(DWORD dwColor, void** phBrush);
typedef LONG (*XuiCreateGradBrushFn)(DWORD type, int nNumStops, const MetroGradientStop* pStops, void** phBrush);
typedef LONG (*XuiSetColorFactorFn)(void* self, DWORD dwColorFactor);
typedef LONG (*XuiPngLoaderFn)(void* pDevice, LPCWSTR szFileName, MetroImageInfo* pImageInfo, void** ppTex);

static volatile LONG g_running        = 1;
static bool          g_xam_hooked     = false;

// Executable .text trampoline slots (24 NOPs = 96 bytes each; plenty for 4 relocated instructions + jump).
#define EMIT_NOP_4()  __emit(0x60000000); __emit(0x60000000); __emit(0x60000000); __emit(0x60000000)
#define EMIT_NOP_24() EMIT_NOP_4(); EMIT_NOP_4(); EMIT_NOP_4(); EMIT_NOP_4(); EMIT_NOP_4(); EMIT_NOP_4()

#pragma optimize("", off)
__declspec(noinline) static void Trampoline_XuiLoadFull()       { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_ExecEpix()          { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_DashSolidBrush()    { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_DashGradBrush()     { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_DashColorFactor()   { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_DashPngLoader1()    { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_DashPngLoader2()    { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_XamSolidBrush()     { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_XamGradBrush()      { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_XamColorFactor()    { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_XamPngLoader()      { EMIT_NOP_24(); }
#pragma optimize("", on)

static void PluginLog(const char* fmt, ...) {
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(msg, sizeof(msg) - 1, fmt, ap);
    va_end(ap);
    msg[sizeof(msg) - 1] = '\0';

    DbgPrint("[metro360] %s\n", msg);

    char line[560];
    int len = _snprintf(line, sizeof(line) - 1, "[%lu] %s\r\n", GetTickCount(), msg);
    if (len < 0) len = static_cast<int>(sizeof(line) - 1);
    line[sizeof(line) - 1] = '\0';

    HANDLE h = CreateFileA(kLogPath, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        SetFilePointer(h, 0, NULL, FILE_END);
        DWORD written = 0;
        WriteFile(h, line, static_cast<DWORD>(len), &written, NULL);
        FlushFileBuffers(h);
        CloseHandle(h);
    }
}

static void NarrowW(LPCWSTR in, char* out, size_t out_size) {
    if (!in) {
        _snprintf(out, out_size - 1, "(null)");
        out[out_size - 1] = '\0';
        return;
    }
    size_t i = 0;
    for (; i + 1 < out_size && in[i] != 0; ++i) {
        out[i] = (in[i] < 0x80) ? static_cast<char>(in[i]) : '?';
    }
    out[i] = '\0';
}

static bool StartsWithInsensitiveW(LPCWSTR s, LPCWSTR prefix) {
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

static bool EqualsInsensitiveW(LPCWSTR a, LPCWSTR b) {
    if (!a || !b) return false;
    while (*a && *b) {
        wchar_t ca = *a++;
        wchar_t cb = *b++;
        if (ca >= L'A' && ca <= L'Z') ca = static_cast<wchar_t>(ca - L'A' + L'a');
        if (cb >= L'A' && cb <= L'Z') cb = static_cast<wchar_t>(cb - L'A' + L'a');
        if (ca != cb) return false;
    }
    return *a == 0 && *b == 0;
}

static bool ContainsInsensitiveA(const char* haystack, const char* needle) {
    if (!haystack || !needle) return false;
    const size_t nlen = strlen(needle);
    for (const char* p = haystack; *p; ++p) {
        if (_strnicmp(p, needle, nlen) == 0) return true;
    }
    return false;
}

static void LinkMount(const char* drive_name, const char* target_device) {
    char sys_link[64];
    char usr_link[64];
    _snprintf(sys_link, sizeof(sys_link) - 1, "\\System??\\%s", drive_name);
    sys_link[sizeof(sys_link) - 1] = '\0';
    _snprintf(usr_link, sizeof(usr_link) - 1, "\\??\\%s", drive_name);
    usr_link[sizeof(usr_link) - 1] = '\0';

    METRO_STRING dev, lnk;
    RtlInitAnsiString(&dev, target_device);

    RtlInitAnsiString(&lnk, usr_link);
    ObDeleteSymbolicLink(&lnk);
    ObCreateSymbolicLink(&lnk, &dev);

    RtlInitAnsiString(&lnk, sys_link);
    ObDeleteSymbolicLink(&lnk);
    ObCreateSymbolicLink(&lnk, &dev);
}

static bool ReadMsvcWString(const void* wstr_obj, char* out_ascii, size_t out_size) {
    if (!out_ascii || out_size == 0) return false;
    out_ascii[0] = '\0';
    if (!wstr_obj || !MmIsAddressValid(const_cast<void*>(wstr_obj))) return false;
    if (!MmIsAddressValid(const_cast<char*>(static_cast<const char*>(wstr_obj)) + 23)) return false;

    const unsigned char* p = static_cast<const unsigned char*>(wstr_obj);
    const ULONG len = *reinterpret_cast<const ULONG*>(p + 16);
    const ULONG cap = *reinterpret_cast<const ULONG*>(p + 20);
    if (len == 0 || len > 512) return false;

    LPCWSTR wptr = (cap >= 8)
        ? *reinterpret_cast<const LPCWSTR*>(p + 0)
        : reinterpret_cast<LPCWSTR>(p + 0);
    if (!wptr || !MmIsAddressValid(const_cast<LPWSTR>(wptr))) return false;

    size_t n = static_cast<size_t>(len);
    if (n >= out_size) n = out_size - 1;
    for (size_t i = 0; i < n; ++i) {
        if (!MmIsAddressValid(const_cast<wchar_t*>(wptr + i))) {
            n = i;
            break;
        }
        const wchar_t ch = wptr[i];
        if (ch == 0) {
            n = i;
            break;
        }
        out_ascii[i] = (ch < 0x80) ? static_cast<char>(ch) : '?';
    }
    out_ascii[n] = '\0';
    return n > 0;
}

static LONG Hook_XuiLoadFull(LPCWSTR uri, void* out_ptr, DWORD arg3) {
    XuiLoadFullFn orig = reinterpret_cast<XuiLoadFullFn>(Trampoline_XuiLoadFull);
    if (!uri) {
        return orig(uri, out_ptr, arg3);
    }

    char narrow[256];
    NarrowW(uri, narrow, sizeof(narrow));

    if (EqualsInsensitiveW(uri, L"epix://dashhome-offline.xml") ||
        EqualsInsensitiveW(uri, L"epix://dashhome.xml")) {
        if (GetFileAttributesA(kCustomHomePath) != static_cast<DWORD>(-1)) {
            const bool is_ru = metro360::IsConsoleRussian();
            const char* loc_path = "metro360:\\dashhome_loc.xml";
            LPCWSTR target = L"file://metro360:/dashhome.xml";
            if (metro360::TranslateManifestXml(kCustomHomePath, loc_path, is_ru)) {
                target = L"file://metro360:/dashhome_loc.xml";
            }
            LONG hr = orig(target, out_ptr, arg3);
            PluginLog("redirect '%s' (ru=%d) -> hr=0x%08lX", narrow, is_ru ? 1 : 0, hr);
            return hr;
        }
        PluginLog("custom dashhome.xml not found, using stock '%s'", narrow);
    }

    // EcNavToLocalEpixManifest builds "epix://metro360_<file>" -> rewrite to file://metro360:/<file>
    if (StartsWithInsensitiveW(uri, L"epix://metro360_")) {
        const bool is_ru = metro360::IsConsoleRussian();
        wchar_t rewritten[260];
        const wchar_t* prefix = L"file://metro360:/";
        const size_t plen = wcslen(prefix);
        const wchar_t* rest = uri + 16;
        size_t rlen = wcslen(rest);
        if (plen + rlen < 250) {
            if (!is_ru && EqualsInsensitiveW(rest, L"layouts.xml")) {
                if (GetFileAttributesA("metro360:\\layouts_en.xml") != static_cast<DWORD>(-1)) {
                    rest = L"layouts_en.xml";
                } else if (metro360::TranslateManifestXml("metro360:\\layouts.xml", "metro360:\\layouts_loc.xml", false)) {
                    rest = L"layouts_loc.xml";
                }
            } else if (!is_ru && EqualsInsensitiveW(rest, L"store.xml")) {
                if (GetFileAttributesA("metro360:\\store_en.xml") != static_cast<DWORD>(-1)) {
                    rest = L"store_en.xml";
                } else if (metro360::TranslateManifestXml("metro360:\\store.xml", "metro360:\\store_loc.xml", false)) {
                    rest = L"store_loc.xml";
                }
            } else if (!is_ru && EqualsInsensitiveW(rest, L"mygames.xml")) {
                if (GetFileAttributesA("metro360:\\mygames_en.xml") != static_cast<DWORD>(-1)) {
                    rest = L"mygames_en.xml";
                }
            } else if (!is_ru && EqualsInsensitiveW(rest, L"myapps.xml")) {
                if (GetFileAttributesA("metro360:\\myapps_en.xml") != static_cast<DWORD>(-1)) {
                    rest = L"myapps_en.xml";
                }
            } else if (!is_ru && StartsWithInsensitiveW(rest, L"previews/") && rlen > 13) {
                char narrow_rest[200];
                NarrowW(rest + 9, narrow_rest, sizeof(narrow_rest));
                size_t nlen = strlen(narrow_rest);
                if (nlen > 4 && _stricmp(narrow_rest + nlen - 4, ".jpg") == 0) {
                    narrow_rest[nlen - 4] = '\0';
                    char en_hdd[220];
                    _snprintf(en_hdd, sizeof(en_hdd) - 1, "metro360:\\previews\\%s_en.jpg", narrow_rest);
                    en_hdd[sizeof(en_hdd) - 1] = '\0';
                    if (GetFileAttributesA(en_hdd) != static_cast<DWORD>(-1)) {
                        wchar_t en_uri[260];
                        swprintf(en_uri, L"file://metro360:/previews/%S_en.jpg", narrow_rest);
                        LONG hr = orig(en_uri, out_ptr, arg3);
                        PluginLog("redirect EN preview '%s' (hr=0x%08lX)", narrow, hr);
                        return hr;
                    }
                }
            }
            wcscpy(rewritten, prefix);
            wcscpy(rewritten + plen, rest);
            LONG hr = orig(rewritten, out_ptr, arg3);
            char narrow_dst[260];
            NarrowW(rewritten, narrow_dst, sizeof(narrow_dst));
            PluginLog("redirect '%s' -> '%s' (hr=0x%08lX)", narrow, narrow_dst, hr);
            return hr;
        }
    }

    if (StartsWithInsensitiveW(uri, L"metro360://")) {
        wchar_t rewritten[260];
        const wchar_t* prefix = L"file://metro360:/";
        const size_t plen = wcslen(prefix);
        const wchar_t* rest = uri + 11;
        size_t rlen = wcslen(rest);
        if (plen + rlen < 259) {
            wcscpy(rewritten, prefix);
            wcscpy(rewritten + plen, rest);
            LONG hr = orig(rewritten, out_ptr, arg3);
            PluginLog("rewrite '%s' -> file://metro360:/... (hr=0x%08lX)", narrow, hr);
            return hr;
        }
    }

    LONG hr = orig(uri, out_ptr, arg3);
    if (ContainsInsensitiveA(narrow, ".xml") || ContainsInsensitiveA(narrow, "epix://")) {
        PluginLog("XuiLoadFull('%s') -> 0x%08lX", narrow, hr);
    }
    return hr;
}

static bool IsSafeXmlName(const char* name) {
    if (!name) return false;
    const size_t len = strlen(name);
    if (len < 5 || len > 64) return false;
    if (_stricmp(name + len - 4, ".xml") != 0) return false;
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

static bool CopyFileAtomicA(const char* src_path, const char* dst_path) {
    HANDLE hSrc = CreateFileA(src_path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hSrc == INVALID_HANDLE_VALUE) {
        return false;
    }

    const DWORD src_size = GetFileSize(hSrc, NULL);
    if (src_size == 0 || src_size == static_cast<DWORD>(-1) || src_size >= 2u * 1024u * 1024u) {
        CloseHandle(hSrc);
        return false;
    }

    HANDLE hDst = CreateFileA(dst_path, GENERIC_WRITE, 0, NULL,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hDst == INVALID_HANDLE_VALUE) {
        CloseHandle(hSrc);
        return false;
    }

    char buf[4096];
    DWORD total = 0;
    bool ok = true;
    while (total < src_size) {
        DWORD to_read = src_size - total;
        if (to_read > sizeof(buf)) to_read = static_cast<DWORD>(sizeof(buf));
        DWORD got = 0;
        if (!ReadFile(hSrc, buf, to_read, &got, NULL) || got == 0) {
            ok = false;
            break;
        }
        DWORD wrote = 0;
        if (!WriteFile(hDst, buf, got, &wrote, NULL) || wrote != got) {
            ok = false;
            break;
        }
        total += wrote;
    }

    if (ok) {
        FlushFileBuffers(hDst);
    }
    CloseHandle(hDst);
    CloseHandle(hSrc);
    return ok && (total == src_size);
}

static void WriteTextFileA(const char* path, const char* text) {
    if (!path || !text) return;
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, text, static_cast<DWORD>(strlen(text)), &written, NULL);
        FlushFileBuffers(h);
        CloseHandle(h);
    }
}

static LONG Hook_ExecEpix(void* self, void* params, DWORD cmd_id, DWORD arg4, DWORD arg5) {
    ExecEpixFn orig = reinterpret_cast<ExecEpixFn>(Trampoline_ExecEpix);
    char param1[260];
    param1[0] = '\0';
    if (params && MmIsAddressValid(params)) {
        ReadMsvcWString(static_cast<const char*>(params) + 40, param1, sizeof(param1));
    }
    PluginLog("ExecEpix(cmd_id=0x%02lX, param='%s')", cmd_id, param1);

    if (cmd_id == 0x1Bu && param1[0] != '\0') {
        if (_stricmp(param1, "@reboot") == 0) {
            PluginLog("Rebooting console via HalReturnToFirmware(HalRebootRoutine)");
            HalReturnToFirmware(kHalRebootRoutine);
            return 0;
        }
        if (_stricmp(param1, "@reload") == 0) {
            PluginLog("Reloading dash.xex via XLaunchNewImage(XLAUNCH_KEYWORD_DASH)");
            XLaunchNewImage(XLAUNCH_KEYWORD_DASH, 0);
            return 0;
        }
        if (_strnicmp(param1, "@layout:", 8) == 0) {
            const char* fname = param1 + 8;
            if (!IsSafeXmlName(fname)) {
                PluginLog("layout switch rejected unsafe filename: '%s'", fname);
                return 0;
            }
            LinkMount("metro360:", kPluginDeviceDir);
            char src[160];
            _snprintf(src, sizeof(src) - 1, "metro360:\\layouts\\%s", fname);
            src[sizeof(src) - 1] = '\0';
            if (!CopyFileAtomicA(src, kCustomHomePath)) {
                PluginLog("layout switch FAILED copying '%s' -> '%s'", src, kCustomHomePath);
                return 0;
            }
            WriteTextFileA(kActiveLayoutPath, fname);
            PluginLog("layout switched to '%s', reloading dash.xex...", fname);
            XLaunchNewImage(XLAUNCH_KEYWORD_DASH, 0);
            return 0;
        }
        if (_strnicmp(param1, "@accent:", 8) == 0) {
            ULONG rgb = metro360::kDefaultAccentRgb;
            if (!metro360::ParseHexRgb(param1 + 8, &rgb)) {
                PluginLog("accent switch rejected invalid hex: '%s'", param1 + 8);
                return 0;
            }
            LinkMount("metro360:", kPluginDeviceDir);
            if (!metro360::SaveAccentToDisk(rgb)) {
                PluginLog("accent switch FAILED saving '#%06lX'", rgb);
                return 0;
            }
            PluginLog("accent switched to #%06lX, reloading dash.xex...", rgb);
            XLaunchNewImage(XLAUNCH_KEYWORD_DASH, 0);
            return 0;
        }
        if (_strnicmp(param1, "@edit:", 6) == 0) {
            const char* mode = param1 + 6;
            const char* target_mode = (_stricmp(mode, "apps") == 0) ? "apps" : "games";
            LinkMount("metro360:", kPluginDeviceDir);
            LinkMount("hdd1:", kHddRootDevice);
            WriteTextFileA("metro360:\\editor_mode.txt", target_mode);
            PluginLog("opening library editor in '%s' mode...", target_mode);
            XLaunchNewImage("hdd1:\\Plugins\\metro360\\editor\\MetroLayoutEditor.xex", 0);
            return 0;
        }
        if (_strnicmp(param1, "@stfs:", 6) == 0) {
            const char* raw_path = param1 + 6;
            char nt_path[280];
            if (_strnicmp(raw_path, "hdd1:\\", 6) == 0) {
                _snprintf(nt_path, sizeof(nt_path) - 1, "%s\\%s", kHddRootDevice, raw_path + 6);
            } else if (_strnicmp(raw_path, "hdd:\\", 5) == 0) {
                _snprintf(nt_path, sizeof(nt_path) - 1, "%s\\%s", kHddRootDevice, raw_path + 5);
            } else if (_strnicmp(raw_path, "usb0:\\", 6) == 0) {
                _snprintf(nt_path, sizeof(nt_path) - 1, "%s\\%s", kUsb0RootDevice, raw_path + 6);
            } else {
                _snprintf(nt_path, sizeof(nt_path) - 1, "%s", raw_path);
            }
            nt_path[sizeof(nt_path) - 1] = '\0';

            typedef DWORD (*XamLaunchFromFileFn)(const char* pkg_path, const char* xex_name, DWORD flags);
            XamLaunchFromFileFn launch_fn = reinterpret_cast<XamLaunchFromFileFn>(ResolveXamProc(0x257));
            if (!launch_fn) {
                PluginLog("STFS launch failed: ResolveXamProc(0x257) returned NULL");
                return 0;
            }
            PluginLog("Launching STFS package: '%s'", nt_path);
            DWORD rc = launch_fn(nt_path, "default.xex", 0);
            PluginLog("XamContentLaunchImageFromFileInternal -> 0x%08lX", static_cast<unsigned long>(rc));
            return 0;
        }
        LinkMount("hdd1:", kHddRootDevice);
        LinkMount("usb0:", kUsb0RootDevice);
        PluginLog("Launching XEX: '%s'", param1);
        XLaunchNewImage(param1, 0);
        return 0;
    }

    return orig(self, params, cmd_id, arg4, arg5);
}

static LONG ForwardGradBrush(XuiCreateGradBrushFn orig, DWORD type, int nNumStops, const MetroGradientStop* pStops, void** phBrush) {
    if (metro360::g_accent_enabled && nNumStops > 0 && nNumStops <= 32 && pStops &&
        MmIsAddressValid(const_cast<MetroGradientStop*>(pStops))) {
        MetroGradientStop copy[32];
        for (int i = 0; i < nNumStops; ++i) {
            copy[i].dwColor = metro360::RemapAccentArgb(pStops[i].dwColor);
            copy[i].fPos    = pStops[i].fPos;
        }
        return orig(type, nNumStops, copy, phBrush);
    }
    return orig(type, nNumStops, pStops, phBrush);
}

static LONG ForwardPngLoader(XuiPngLoaderFn orig, void* pDevice, LPCWSTR szFileName, MetroImageInfo* pImageInfo, void** ppTex) {
    if (!metro360::g_accent_enabled) {
        return orig(pDevice, szFileName, pImageInfo, ppTex);
    }
    MetroImageInfo local_info;
    ZeroMemory(&local_info, sizeof(local_info));
    MetroImageInfo* use_info = pImageInfo ? pImageInfo : &local_info;
    LONG hr = orig(pDevice, szFileName, use_info, ppTex);
    if (hr >= 0 && ppTex && *ppTex && use_info->Format == kFmtLinA8R8G8B8 &&
        metro360::IsSystemUiPngUri(szFileName)) {
        metro360::RecolorLinearPngTexture(pDevice, *ppTex, use_info->Width, use_info->Height);
    }
    return hr;
}

static LONG Hook_DashSolidBrush(DWORD dwColor, void** phBrush) {
    return reinterpret_cast<XuiCreateSolidBrushFn>(Trampoline_DashSolidBrush)(
        metro360::RemapAccentArgb(dwColor), phBrush);
}
static LONG Hook_DashGradBrush(DWORD type, int nNumStops, const MetroGradientStop* pStops, void** phBrush) {
    return ForwardGradBrush(reinterpret_cast<XuiCreateGradBrushFn>(Trampoline_DashGradBrush), type, nNumStops, pStops, phBrush);
}
static LONG Hook_DashColorFactor(void* self, DWORD dwColorFactor) {
    return reinterpret_cast<XuiSetColorFactorFn>(Trampoline_DashColorFactor)(
        self, metro360::RemapAccentArgb(dwColorFactor));
}
static LONG Hook_DashPngLoader1(void* pDevice, LPCWSTR szFileName, MetroImageInfo* pImageInfo, void** ppTex) {
    return ForwardPngLoader(reinterpret_cast<XuiPngLoaderFn>(Trampoline_DashPngLoader1), pDevice, szFileName, pImageInfo, ppTex);
}
static LONG Hook_DashPngLoader2(void* pDevice, LPCWSTR szFileName, MetroImageInfo* pImageInfo, void** ppTex) {
    return ForwardPngLoader(reinterpret_cast<XuiPngLoaderFn>(Trampoline_DashPngLoader2), pDevice, szFileName, pImageInfo, ppTex);
}

static LONG Hook_XamSolidBrush(DWORD dwColor, void** phBrush) {
    return reinterpret_cast<XuiCreateSolidBrushFn>(Trampoline_XamSolidBrush)(
        metro360::RemapAccentArgb(dwColor), phBrush);
}
static LONG Hook_XamGradBrush(DWORD type, int nNumStops, const MetroGradientStop* pStops, void** phBrush) {
    return ForwardGradBrush(reinterpret_cast<XuiCreateGradBrushFn>(Trampoline_XamGradBrush), type, nNumStops, pStops, phBrush);
}
static LONG Hook_XamColorFactor(void* self, DWORD dwColorFactor) {
    return reinterpret_cast<XuiSetColorFactorFn>(Trampoline_XamColorFactor)(
        self, metro360::RemapAccentArgb(dwColorFactor));
}
static LONG Hook_XamPngLoader(void* pDevice, LPCWSTR szFileName, MetroImageInfo* pImageInfo, void** ppTex) {
    return ForwardPngLoader(reinterpret_cast<XuiPngLoaderFn>(Trampoline_XamPngLoader), pDevice, szFileName, pImageInfo, ppTex);
}

static bool InstallXamHooks() {
    char hex[7];
    metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
    PluginLog("installing xam.xex accent hooks (accent=#%s)...", hex);

    bool ok_sb = metro360::InstallDetour4(
        kAddrXamSolidBrush, kExpXamSolidBrush,
        reinterpret_cast<void*>(Hook_XamSolidBrush),
        reinterpret_cast<void*>(Trampoline_XamSolidBrush), 24);
    PluginLog("xam hook SolidBrush @ 0x%08lX: %s", kAddrXamSolidBrush, ok_sb ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_gb = metro360::InstallDetour4(
        kAddrXamGradBrush, kExpXamGradBrush,
        reinterpret_cast<void*>(Hook_XamGradBrush),
        reinterpret_cast<void*>(Trampoline_XamGradBrush), 24);
    PluginLog("xam hook GradBrush @ 0x%08lX: %s", kAddrXamGradBrush, ok_gb ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_cf = metro360::InstallDetour4(
        kAddrXamColorFactor, kExpXamColorFactor,
        reinterpret_cast<void*>(Hook_XamColorFactor),
        reinterpret_cast<void*>(Trampoline_XamColorFactor), 24);
    PluginLog("xam hook ColorFactor @ 0x%08lX: %s", kAddrXamColorFactor, ok_cf ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_pl = metro360::InstallDetour4(
        kAddrXamPngLoader, kExpXamPngLoader,
        reinterpret_cast<void*>(Hook_XamPngLoader),
        reinterpret_cast<void*>(Trampoline_XamPngLoader), 24);
    PluginLog("xam hook PngLoader @ 0x%08lX: %s", kAddrXamPngLoader, ok_pl ? "OK" : "SIGNATURE_MISMATCH");

    return ok_sb || ok_gb || ok_cf || ok_pl;
}

static bool InstallDashHooks() {
    char hex[7];
    metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
    PluginLog("dash.xex signature matched at 0x%08lX (accent=#%s), installing hooks...", kAddrXuiLoadFull, hex);

    bool ok_load = metro360::InstallDetour4(
        kAddrXuiLoadFull, kExpXuiLoadFull,
        reinterpret_cast<void*>(Hook_XuiLoadFull),
        reinterpret_cast<void*>(Trampoline_XuiLoadFull),
        24);
    PluginLog("hook XuiLoadFull @ 0x%08lX: %s", kAddrXuiLoadFull, ok_load ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_exec = metro360::InstallDetour4(
        kAddrExecEpix, kExpExecEpix,
        reinterpret_cast<void*>(Hook_ExecEpix),
        reinterpret_cast<void*>(Trampoline_ExecEpix),
        24);
    PluginLog("hook ExecEpix @ 0x%08lX: %s", kAddrExecEpix, ok_exec ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_nav = false;
    if (metro360::VerifyWords(kAddrNavLocalGate, &kExpNavLocalGate, 1)) {
        ok_nav = metro360::WriteU32(kAddrNavLocalGate, kPatNavLocalGate);
    }
    PluginLog("patch EcNavToLocalEpixManifest gate @ 0x%08lX: %s", kAddrNavLocalGate,
              ok_nav ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_launch = false;
    if (metro360::VerifyWords(kAddrLaunchLocGate, &kExpLaunchLocGate, 1)) {
        ok_launch = metro360::WriteU32(kAddrLaunchLocGate, kPatLaunchLocGate);
    }
    PluginLog("patch EcLaunchLocalTitle gate @ 0x%08lX: %s", kAddrLaunchLocGate,
              ok_launch ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dsb = metro360::InstallDetour4(
        kAddrDashSolidBrush, kExpDashSolidBrush,
        reinterpret_cast<void*>(Hook_DashSolidBrush),
        reinterpret_cast<void*>(Trampoline_DashSolidBrush), 24);
    PluginLog("dash hook SolidBrush @ 0x%08lX: %s", kAddrDashSolidBrush, ok_dsb ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dgb = metro360::InstallDetour4(
        kAddrDashGradBrush, kExpDashGradBrush,
        reinterpret_cast<void*>(Hook_DashGradBrush),
        reinterpret_cast<void*>(Trampoline_DashGradBrush), 24);
    PluginLog("dash hook GradBrush @ 0x%08lX: %s", kAddrDashGradBrush, ok_dgb ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dcf = metro360::InstallDetour4(
        kAddrDashColorFactor, kExpDashColorFactor,
        reinterpret_cast<void*>(Hook_DashColorFactor),
        reinterpret_cast<void*>(Trampoline_DashColorFactor), 24);
    PluginLog("dash hook ColorFactor @ 0x%08lX: %s", kAddrDashColorFactor, ok_dcf ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dpl1 = metro360::InstallDetour4(
        kAddrDashPngLoader1, kExpDashPngLoader1,
        reinterpret_cast<void*>(Hook_DashPngLoader1),
        reinterpret_cast<void*>(Trampoline_DashPngLoader1), 24);
    PluginLog("dash hook PngLoader1 @ 0x%08lX: %s", kAddrDashPngLoader1, ok_dpl1 ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dpl2 = metro360::InstallDetour4(
        kAddrDashPngLoader2, kExpDashPngLoader2,
        reinterpret_cast<void*>(Hook_DashPngLoader2),
        reinterpret_cast<void*>(Trampoline_DashPngLoader2), 24);
    PluginLog("dash hook PngLoader2 @ 0x%08lX: %s", kAddrDashPngLoader2, ok_dpl2 ? "OK" : "SIGNATURE_MISMATCH");

    return ok_load || ok_exec || ok_nav || ok_launch || ok_dsb || ok_dgb || ok_dcf || ok_dpl1 || ok_dpl2;
}

static DWORD WINAPI MonitorThread(LPVOID) {
    LinkMount("metro360:", kPluginDeviceDir);
    LinkMount("hdd1:", kHddRootDevice);
    metro360::LoadAccentFromDisk();
    char hex[7];
    metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
    PluginLog("metro360-redux plugin started (build=%u, lang=%lu, ru=%d, accent=#%s)",
              XboxKrnlVersion ? XboxKrnlVersion->Build : 0,
              static_cast<unsigned long>(metro360::GetConsoleLanguageCode()),
              metro360::IsConsoleRussian() ? 1 : 0,
              hex);
    metro360::StartLayoutSyncServer(&g_running, PluginLog, LinkMount);

    // Keep trampoline references live against aggressive linker stripping.
    volatile ULONG keep_t[] = {
        reinterpret_cast<ULONG>(Trampoline_XuiLoadFull),
        reinterpret_cast<ULONG>(Trampoline_ExecEpix),
        reinterpret_cast<ULONG>(Trampoline_DashSolidBrush),
        reinterpret_cast<ULONG>(Trampoline_DashGradBrush),
        reinterpret_cast<ULONG>(Trampoline_DashColorFactor),
        reinterpret_cast<ULONG>(Trampoline_DashPngLoader1),
        reinterpret_cast<ULONG>(Trampoline_DashPngLoader2),
        reinterpret_cast<ULONG>(Trampoline_XamSolidBrush),
        reinterpret_cast<ULONG>(Trampoline_XamGradBrush),
        reinterpret_cast<ULONG>(Trampoline_XamColorFactor),
        reinterpret_cast<ULONG>(Trampoline_XamPngLoader)
    };
    (void)keep_t;

    while (g_running) {
        if (!g_xam_hooked && metro360::VerifyWords(kAddrXamSolidBrush, kExpXamSolidBrush, 4)) {
            g_xam_hooked = true;
            InstallXamHooks();
        }
        // Direct RAM signature check is reliable across both Flash and SystemExtPartition dash.xex.
        // Once patched, VerifyWords returns false until dash.xex is reloaded from scratch.
        if (metro360::VerifyWords(kAddrXuiLoadFull, kExpXuiLoadFull, 4)) {
            LinkMount("metro360:", kPluginDeviceDir);
            LinkMount("hdd1:", kHddRootDevice);
            metro360::LoadAccentFromDisk();
            InstallDashHooks();
        }
        Sleep(10);
    }
    return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HANDLE hModule, DWORD ulReason, LPVOID lpReserved) {
    (void)hModule;
    (void)lpReserved;

    if (ulReason == DLL_PROCESS_ATTACH) {
        if (!XboxKrnlVersion || XboxKrnlVersion->Build != kTargetBuild) {
            DbgPrint("[metro360] Unsupported kernel build %u (expected %u)\n",
                     XboxKrnlVersion ? XboxKrnlVersion->Build : 0, kTargetBuild);
            return TRUE;
        }
        HANDLE hThread = NULL;
        DWORD tid = 0;
        ExCreateThread(&hThread, 0x10000, &tid, NULL, MonitorThread, NULL, 0x02);
        if (hThread) {
            CloseHandle(hThread);
        }
    } else if (ulReason == DLL_PROCESS_DETACH) {
        g_running = 0;
    }
    return TRUE;
}
