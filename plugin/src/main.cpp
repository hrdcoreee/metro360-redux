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
#include "library_inject.h"

namespace metro360 {
volatile ULONG g_accent_rgb      = kDefaultAccentRgb;
volatile LONG  g_accent_enabled  = 0;
volatile float g_accent_target_h = 120.0f;
volatile float g_accent_s_scale  = 1.0f;
volatile float g_accent_v_scale  = 1.0f;

CRITICAL_SECTION g_lib_cs;
volatile LONG    g_lib_cs_state  = 0;
volatile LONG    g_lib_loaded    = 0;
volatile LONG    g_lib_dirty     = 1;
LibraryItem      g_lib_items[kMaxLibraryItems];
int              g_lib_count     = 0;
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

// Verified addresses in dash.xex 2.0.17559.0 SystemExtPartition (Flash dash.xex = +0xA00)
const ULONG kAddrEnumDeviceContent = 0x92263F40u;
const ULONG kAddrInsertSortedEntry = 0x922605C8u;
const ULONG kAddrAddTitleInfo      = 0x922BDBA0u;
const ULONG kAddrTitleGetData      = 0x922C0D28u;
const ULONG kAddrTitleLaunch       = 0x922C0EF0u;
const ULONG kAddrLaunchContent     = 0x92188E60u;
const ULONG kAddrStartMetaTask     = 0x922C5448u;  // +0xA00 -> 0x922C5E48 (verified live)
const ULONG kAddrFinishMetaTask    = 0x922C6978u;  // +0xA00 -> 0x922C7378 (verified live)

const ULONG kExpEnumDeviceContent[4] = { 0x7D8802A6u, 0x4BF342D5u, 0x9421FF60u, 0x7C7D1B78u };
const ULONG kExpInsertSortedEntry[4] = { 0x7D8802A6u, 0x4BF37C55u, 0x9421FF70u, 0x81630004u };
const ULONG kExpAddTitleInfo[4]      = { 0x7D8802A6u, 0x9181FFF8u, 0xFBC1FFE8u, 0xFBE1FFF0u };
const ULONG kExpTitleGetData[4]      = { 0x80C30454u, 0x38600000u, 0x2B060000u, 0x4D9A0020u };
const ULONG kExpTitleLaunch[4]       = { 0x7D8802A6u, 0x4BED7329u, 0x9421FC90u, 0x7C7F1B78u };
const ULONG kExpLaunchContent[4]     = { 0x7D8802A6u, 0x4800F3C1u, 0x9421FE70u, 0x816301FCu };
const ULONG kExpStartMetaTask[4]     = { 0x7D8802A6u, 0x9181FFF8u, 0xFBC1FFE8u, 0xFBE1FFF0u };
const ULONG kExpFinishMetaTask[4]    = { 0x7D8802A6u, 0x4BED1899u, 0x9421FF60u, 0x81630244u };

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

// Live-verified embedded Lua 5.1 bytecode patches in dash.xex RAM (unaligned addresses!).
// 1) DataSet.Library GetPage pc=56: skip `v.title = nil` for non-built-in apps (Category != 0).
const ULONG kAddrLuaKeepAppTitle  = 0x92F96046u;
const BYTE  kExpLuaKeepAppTitle[4] = { 0x8Bu, 0xC6u, 0x02u, 0x09u };  // SETTABLE 8, 'title', nil
const BYTE  kPatLuaKeepAppTitle[4] = { 0x80u, 0x06u, 0xC0u, 0x16u };  // JMP -> 85 (sBx=28)

// 2) Marketplace.GameLibrary ConvertToLibraryItem pc=10: seed boxart (R6) from content.boxart (SlotImage).
const ULONG kAddrLuaBoxartFromImg  = 0x92FB7943u;
const BYTE  kExpLuaBoxartFromImg[4] = { 0x00u, 0x01u, 0x41u, 0x81u };  // LOADK R6, ''
const BYTE  kPatLuaBoxartFromImg[4] = { 0x00u, 0xC7u, 0xC1u, 0x86u };  // GETTABLE 6, R1, K[31]='boxart'

// 3) LuaTitleInfo property getter "SlotImage" strcmp site (alias "boxart" -> t+536).
const ULONG kAddrSlotImageCmp      = 0x928AE628u;
const ULONG kExpSlotImageCmp[4]    = { 0x3D609212u, 0x7FC3F378u, 0x388B6A40u, 0x4BAC29A5u };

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
typedef LONG  (*XuiPngLoaderFn)(void* pDevice, LPCWSTR szFileName, MetroImageInfo* pImageInfo, void** ppTex);
typedef void  (*EnumDeviceContentFn)(void* mgr, void* devInfo, DWORD flags);
typedef int   (*InsertSortedEntryFn)(void* sortedArr, const void* entry512);
typedef BOOL  (*AddTitleInfoFn)(void* mgr, void* ti);
typedef void* (*TitleGetDataFn)(void* ti);
typedef LONG  (*TitleLaunchFn)(void* ti, DWORD dwUserIndex, DWORD arg3, DWORD arg4);
typedef DWORD (*LaunchContentFn)(void* pContent512, const char* szXexName, void* pLaunchData, DWORD dwLaunchDataSize);
typedef LONG  (*MetaTaskFn)(void* task, BYTE* pDone);
typedef LPWSTR (*TitleGetImagePathVFn)(void* ti);

static volatile LONG       g_running              = 1;
static bool                g_xam_hooked           = false;
static InsertSortedEntryFn g_fn_InsertSortedEntry = NULL;
static TitleGetDataFn      g_fn_TitleGetData      = NULL;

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
__declspec(noinline) static void Trampoline_EnumDeviceContent() { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_AddTitleInfo()      { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_TitleLaunch()       { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_LaunchContent()     { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_StartMetaTask()     { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_FinishMetaTask()    { EMIT_NOP_24(); }
__declspec(noinline) static void Trampoline_MatchBoxart()       { EMIT_NOP_24(); }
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

    // Redirect stock gameslibrary:/applibrary: boxart URLs to downloaded metro360:\covers\*.jpg
    {
        wchar_t cov_uri[260];
        if (metro360::ResolveCoverUriFromBoxartUrl(uri, cov_uri)) {
            LONG hr = orig(cov_uri, out_ptr, arg3);
            char narrow_cov[260];
            NarrowW(cov_uri, narrow_cov, sizeof(narrow_cov));
            PluginLog("[lib] boxart '%s' -> '%s' (hr=0x%08lX)", narrow, narrow_cov, hr);
            return hr;
        }
    }

    LONG hr = orig(uri, out_ptr, arg3);
    if (ContainsInsensitiveA(narrow, ".xml") ||
        ContainsInsensitiveA(narrow, "epix://") ||
        ContainsInsensitiveA(narrow, "metro360:/covers/")) {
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

static ULONG ResolveDashFn(ULONG live_addr, const ULONG expected[4]) {
    if (metro360::VerifyWords(live_addr, expected, 4)) {
        return live_addr;
    }
    const ULONG flash_addr = live_addr + 0xA00u;
    if (metro360::VerifyWords(flash_addr, expected, 4)) {
        return flash_addr;
    }
    return 0;
}

static bool LaunchCustomTarget(const char* raw_launch, const char* via) {
    if (!raw_launch || raw_launch[0] == '\0') return false;
    LinkMount("hdd1:", kHddRootDevice);
    LinkMount("usb0:", kUsb0RootDevice);
    if (_strnicmp(raw_launch, "@stfs:", 6) == 0) {
        const char* raw_path = raw_launch + 6;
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
            PluginLog("[lib] %s STFS failed: ResolveXamProc(0x257) NULL", via);
            return false;
        }
        PluginLog("[lib] %s STFS -> '%s'", via, nt_path);
        launch_fn(nt_path, "default.xex", 0);
        return true;
    }
    PluginLog("[lib] %s -> '%s'", via, raw_launch);
    XLaunchNewImage(raw_launch, 0);
    return true;
}

static void Hook_EnumDeviceContent(void* mgr, void* devInfo, DWORD flags) {
    EnumDeviceContentFn orig = reinterpret_cast<EnumDeviceContentFn>(Trampoline_EnumDeviceContent);
    orig(mgr, devInfo, flags);

    if (!devInfo || !g_fn_InsertSortedEntry) return;
    if (!MmIsAddressValid(devInfo) || !MmIsAddressValid(static_cast<BYTE*>(devInfo) + 560)) return;

    BYTE* dev = static_cast<BYTE*>(devInfo);
    const DWORD dev_id   = *reinterpret_cast<const DWORD*>(dev + 256);
    const DWORD dev_type = *reinterpret_cast<const DWORD*>(dev + 260);
    if ((dev_type & 0x1Fu) != 1u || dev_id == 0) return;  // HDD only

    metro360::LoadLibraryFromDisk(false);

    BYTE* sorted_arr = dev + 504;
    void* rwlock     = dev + 520;
    bool already[metro360::kMaxLibraryItems];
    ZeroMemory(already, sizeof(already));

    int inj_games = 0;
    int inj_apps  = 0;
    int total_after = 0;

    ExAcquireReadWriteLockExclusive(rwlock);

    BYTE* base_ptr = *reinterpret_cast<BYTE**>(sorted_arr + 0);
    int cur_cnt    = *reinterpret_cast<int*>(sorted_arr + 8);

    EnterCriticalSection(&metro360::g_lib_cs);

    if (base_ptr && MmIsAddressValid(base_ptr) && cur_cnt > 0 && cur_cnt <= 2048) {
        for (int e = 0; e < cur_cnt; ++e) {
            BYTE* entry = base_ptr + static_cast<size_t>(e) * 512u;
            if (!MmIsAddressValid(entry) || !MmIsAddressValid(entry + 511)) break;
            const char* fn = reinterpret_cast<const char*>(entry + 264);
            const DWORD tid = *reinterpret_cast<const DWORD*>(entry + 320);

            if (strncmp(fn, "M360_", 5) == 0) {
                for (int i = 0; i < metro360::g_lib_count; ++i) {
                    if (!metro360::g_lib_items[i].is_stfs &&
                        _stricmp(metro360::g_lib_items[i].marker, fn) == 0) {
                        already[i] = true;
                        break;
                    }
                }
            } else if (tid != 0) {
                // Apply custom display name override for existing real STFS games too.
                for (int i = 0; i < metro360::g_lib_count; ++i) {
                    if (metro360::g_lib_items[i].is_stfs &&
                        metro360::g_lib_items[i].orig_tid == tid &&
                        metro360::g_lib_items[i].title_w[0] != 0) {
                        metro360::LibWcsCopySafe(reinterpret_cast<WCHAR*>(entry + 8), 64,
                                                 metro360::g_lib_items[i].title_w);
                        break;
                    }
                }
            }
        }
    }

    for (int i = 0; i < metro360::g_lib_count; ++i) {
        const metro360::LibraryItem& it = metro360::g_lib_items[i];
        if (it.is_stfs || already[i] || it.launch[0] == '\0') continue;

        BYTE buf[512];
        ZeroMemory(buf, sizeof(buf));
        *reinterpret_cast<DWORD*>(buf + 0)   = dev_id;
        *reinterpret_cast<DWORD*>(buf + 4)   = it.is_app ? metro360::kContentTypeApp : metro360::kContentTypeGod;
        metro360::LibWcsCopySafe(reinterpret_cast<WCHAR*>(buf + 8), 64, it.title_w);
        metro360::LibStrCopy(reinterpret_cast<char*>(buf + 264), 42, it.marker);
        *reinterpret_cast<DWORD*>(buf + 308) = it.is_app ? metro360::kAppCategoryApps : 0u;
        *reinterpret_cast<DWORD*>(buf + 320) = it.effective_tid;
        *reinterpret_cast<DWORD*>(buf + 508) = 0u;

        // Avoid holding g_lib_cs while calling dash.xex array insertion? Safe because lock order is always ERWLOCK -> g_lib_cs.
        int rc = g_fn_InsertSortedEntry(sorted_arr, buf);
        if (rc != -1) {
            if (it.is_app) inj_apps++;
            else inj_games++;
        }
    }

    LeaveCriticalSection(&metro360::g_lib_cs);
    total_after = *reinterpret_cast<int*>(sorted_arr + 8);

    ExReleaseReadWriteLock(rwlock);

    PluginLog("[lib] injected %d games, %d apps into HDD GameLibrary (total entries=%d)",
              inj_games, inj_apps, total_after);
}

static int Hook_MatchSlotOrBoxart(const char* key) {
    if (!key) return 1;
    if (strcmp(key, "SlotImage") == 0) return 0;
    if (strcmp(key, "boxart") == 0) return 0;
    return 1;
}

static bool ApplyTitleCustomizations(void* ti, const char* marker, bool allow_fallback_icon) {
    if (!ti || !MmIsAddressValid(ti) || !MmIsAddressValid(static_cast<BYTE*>(ti) + 9308 + 127)) {
        return false;
    }
    BYTE* t = static_cast<BYTE*>(ti);
    const DWORD tid = *reinterpret_cast<const DWORD*>(t + 8);
    const bool is_marker = metro360::LibIsMarker(marker);
    const bool is_app = is_marker && metro360::FindIsAppByMarker(marker);

    // Ensure injected apps always carry the Apps category bit so they appear in applibrary:_LibraryType=apps;.
    if (is_app) {
        *reinterpret_cast<DWORD*>(t + 1076) = metro360::kAppCategoryApps;
    }

    // Apply custom display name override (both injected .xex and renamed GOD/XBLA).
    WCHAR custom_name[64];
    if (metro360::FindTitleOverride(tid, marker, custom_name)) {
        metro360::LibWcsCopySafe(reinterpret_cast<WCHAR*>(t + 9308), 64, custom_name);
    }

    // Separate boxart (SlotImage @ t+536) from thumbnail (ImagePath @ vtable[2](ti)).
    WCHAR cov_uri[260];
    bool has_cover = metro360::ResolveCoverUriForTitle(tid, marker, cov_uri);
    if (has_cover) {
        metro360::LibWcsCopySafe(reinterpret_cast<WCHAR*>(t + 536), 260, cov_uri);

        void** vt = *reinterpret_cast<void***>(t);
        if (vt && MmIsAddressValid(vt) && MmIsAddressValid(vt + 2) && vt[2] &&
            MmIsAddressValid(vt[2])) {
            TitleGetImagePathVFn get_img_buf = reinterpret_cast<TitleGetImagePathVFn>(vt[2]);
            LPWSTR img_dst = get_img_buf(ti);
            if (img_dst && MmIsAddressValid(img_dst) && MmIsAddressValid(img_dst + 259)) {
                metro360::LibWcsCopySafe(img_dst, 260, cov_uri);
                t[1069] = 1;  // bHasImagePath = TRUE (instant ready, skips 10s wait!)
            }
        }
    } else {
        // Clear SlotImage so content.boxart returns nil (prevents stretched icons/thumbnails in img_0).
        *reinterpret_cast<WCHAR*>(t + 536) = 0;

        WCHAR icon_uri[260];
        bool set_thumb = false;
        if (is_app) {
            if (!metro360::FindIconUriByMarker(marker, icon_uri)) {
                metro360::LibWcsCopySafe(icon_uri, 260, L"common://ico_64x_Apps.png");
            }
            set_thumb = true;
        } else if (allow_fallback_icon && is_marker) {
            metro360::LibWcsCopySafe(icon_uri, 260, L"common://ico_64x_controller.png");
            set_thumb = true;
        }

        if (set_thumb) {
            void** vt = *reinterpret_cast<void***>(t);
            if (vt && MmIsAddressValid(vt) && MmIsAddressValid(vt + 2) && vt[2] &&
                MmIsAddressValid(vt[2])) {
                TitleGetImagePathVFn get_img_buf = reinterpret_cast<TitleGetImagePathVFn>(vt[2]);
                LPWSTR img_dst = get_img_buf(ti);
                if (img_dst && MmIsAddressValid(img_dst) && MmIsAddressValid(img_dst + 259)) {
                    metro360::LibWcsCopySafe(img_dst, 260, icon_uri);
                    t[1069] = 1;
                }
            }
        }
    }
    return has_cover;
}

static BOOL Hook_AddTitleInfo(void* mgr, void* ti) {
    AddTitleInfoFn orig = reinterpret_cast<AddTitleInfoFn>(Trampoline_AddTitleInfo);
    if (ti && MmIsAddressValid(ti) && MmIsAddressValid(static_cast<BYTE*>(ti) + 9308 + 127)) {
        BYTE* t = static_cast<BYTE*>(ti);
        const DWORD tid   = *reinterpret_cast<const DWORD*>(t + 8);
        const DWORD ctype = *reinterpret_cast<const DWORD*>(t + 1072);
        void* pContent    = g_fn_TitleGetData ? g_fn_TitleGetData(ti) : NULL;
        const char* marker = (pContent && MmIsAddressValid(pContent) &&
                              MmIsAddressValid(static_cast<BYTE*>(pContent) + 305))
            ? reinterpret_cast<const char*>(static_cast<BYTE*>(pContent) + 264)
            : NULL;

        const bool is_marker = metro360::LibIsMarker(marker);
        const bool has_cover = ApplyTitleCustomizations(ti, marker, true);
        const DWORD cat = *reinterpret_cast<const DWORD*>(t + 1076);
        if (has_cover) {
            PluginLog("[lib] cover applied for TID=0x%08lX marker='%s'",
                      static_cast<unsigned long>(tid), marker ? marker : "");
        }
        if (is_marker) {
            PluginLog("[lib] AddTitleInfo TID=0x%08lX ctype=0x%lX cat=0x%lX marker='%s' cover=%d",
                      static_cast<unsigned long>(tid),
                      static_cast<unsigned long>(ctype),
                      static_cast<unsigned long>(cat),
                      marker ? marker : "",
                      has_cover ? 1 : 0);
        }
    }
    return orig(mgr, ti);
}

static LONG Hook_StartMetaTask(void* task, BYTE* pDone) {
    MetaTaskFn orig_start  = reinterpret_cast<MetaTaskFn>(Trampoline_StartMetaTask);
    MetaTaskFn orig_finish = reinterpret_cast<MetaTaskFn>(Trampoline_FinishMetaTask);

    if (task && MmIsAddressValid(task) && MmIsAddressValid(static_cast<BYTE*>(task) + 583)) {
        BYTE* tk = static_cast<BYTE*>(task);
        const char* marker = reinterpret_cast<const char*>(tk + 288);
        if (metro360::LibIsMarker(marker)) {
            char marker_copy[44];
            metro360::LibStrCopy(marker_copy, sizeof(marker_copy), marker);

            BYTE* pLoad = *reinterpret_cast<BYTE**>(tk + 580);
            void* ti = NULL;
            if (pLoad && MmIsAddressValid(pLoad) && MmIsAddressValid(pLoad + 368)) {
                // Force S_OK so FinishContentMetaTask skips RemoveTitleInfo!
                *reinterpret_cast<LONG*>(pLoad + 12) = 0;
                BYTE* pContent = *reinterpret_cast<BYTE**>(pLoad + 360);
                if (pContent && MmIsAddressValid(pContent) && MmIsAddressValid(pContent + 38403)) {
                    *reinterpret_cast<DWORD*>(pContent + 38400) = *reinterpret_cast<const DWORD*>(tk + 348);
                } else {
                    pLoad[368] = 0;
                }
                ti = *reinterpret_cast<void**>(pLoad + 364);
                if (ti && MmIsAddressValid(ti)) {
                    ApplyTitleCustomizations(ti, marker_copy, true);
                }
            }

            // Finish synchronously via stock trampoline (frees pLoad, sets *pDone=1, returns S_OK).
            LONG hr = orig_finish(task, pDone);
            if (ti && MmIsAddressValid(ti)) {
                ApplyTitleCustomizations(ti, marker_copy, true);
            }
            PluginLog("[lib] StartMetaTask bypassed STFS for '%s' -> hr=0x%08lX", marker_copy, hr);
            return hr;
        }
    }
    return orig_start(task, pDone);
}

static LONG Hook_FinishMetaTask(void* task, BYTE* pDone) {
    MetaTaskFn orig = reinterpret_cast<MetaTaskFn>(Trampoline_FinishMetaTask);

    void* ti = NULL;
    char marker_copy[44];
    marker_copy[0] = '\0';
    if (task && MmIsAddressValid(task) && MmIsAddressValid(static_cast<BYTE*>(task) + 583)) {
        BYTE* tk = static_cast<BYTE*>(task);
        metro360::LibStrCopy(marker_copy, sizeof(marker_copy), reinterpret_cast<const char*>(tk + 288));
        BYTE* pLoad = *reinterpret_cast<BYTE**>(tk + 580);
        if (pLoad && MmIsAddressValid(pLoad) && MmIsAddressValid(pLoad + 367)) {
            ti = *reinterpret_cast<void**>(pLoad + 364);
        }
    }

    LONG hr = orig(task, pDone);
    if (hr >= 0 && pDone && MmIsAddressValid(pDone) && *pDone != 0 && ti && MmIsAddressValid(ti)) {
        ApplyTitleCustomizations(ti, marker_copy, true);
    }
    return hr;
}

static LONG Hook_TitleLaunch(void* ti, DWORD dwUserIndex, DWORD arg3, DWORD arg4) {
    TitleLaunchFn orig = reinterpret_cast<TitleLaunchFn>(Trampoline_TitleLaunch);
    if (ti && MmIsAddressValid(ti) && g_fn_TitleGetData) {
        void* pContent = g_fn_TitleGetData(ti);
        if (pContent && MmIsAddressValid(pContent) &&
            MmIsAddressValid(static_cast<BYTE*>(pContent) + 323)) {
            const char* fn = reinterpret_cast<const char*>(static_cast<BYTE*>(pContent) + 264);
            const DWORD tid = *reinterpret_cast<const DWORD*>(static_cast<BYTE*>(pContent) + 320);
            char launch[240];
            if (metro360::FindCustomEntryByMarkerOrTid(fn, tid, launch)) {
                LaunchCustomTarget(launch, "TitleLaunch");
                return 0;
            }
        }
    }
    return orig(ti, dwUserIndex, arg3, arg4);
}

static DWORD Hook_LaunchContent(void* pContent, const char* szXex, void* pLaunchData, DWORD dwLaunchDataSize) {
    LaunchContentFn orig = reinterpret_cast<LaunchContentFn>(Trampoline_LaunchContent);
    if (pContent && MmIsAddressValid(pContent) &&
        MmIsAddressValid(static_cast<BYTE*>(pContent) + 323)) {
        const char* fn = reinterpret_cast<const char*>(static_cast<BYTE*>(pContent) + 264);
        const DWORD tid = *reinterpret_cast<const DWORD*>(static_cast<BYTE*>(pContent) + 320);
        char launch[240];
        if (metro360::FindCustomEntryByMarkerOrTid(fn, tid, launch)) {
            LaunchCustomTarget(launch, "LaunchContent");
            return 0;
        }
    }
    return orig(pContent, szXex, pLaunchData, dwLaunchDataSize);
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

    // Stock gameslibrary: / applibrary: direct injection hooks & helpers
    const ULONG addr_ins = ResolveDashFn(kAddrInsertSortedEntry, kExpInsertSortedEntry);
    g_fn_InsertSortedEntry = addr_ins ? reinterpret_cast<InsertSortedEntryFn>(addr_ins) : NULL;
    PluginLog("dash helper InsertSortedEntry @ 0x%08lX: %s", addr_ins, addr_ins ? "OK" : "SIGNATURE_MISMATCH");

    const ULONG addr_tgd = ResolveDashFn(kAddrTitleGetData, kExpTitleGetData);
    g_fn_TitleGetData = addr_tgd ? reinterpret_cast<TitleGetDataFn>(addr_tgd) : NULL;
    PluginLog("dash helper TitleGetData @ 0x%08lX: %s", addr_tgd, addr_tgd ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_enum = false;
    const ULONG addr_enum = ResolveDashFn(kAddrEnumDeviceContent, kExpEnumDeviceContent);
    if (addr_enum) {
        ok_enum = metro360::InstallDetour4(
            addr_enum, kExpEnumDeviceContent,
            reinterpret_cast<void*>(Hook_EnumDeviceContent),
            reinterpret_cast<void*>(Trampoline_EnumDeviceContent), 24);
    }
    PluginLog("dash hook EnumDeviceContent @ 0x%08lX: %s", addr_enum, ok_enum ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_add = false;
    const ULONG addr_add = ResolveDashFn(kAddrAddTitleInfo, kExpAddTitleInfo);
    if (addr_add) {
        ok_add = metro360::InstallDetour4(
            addr_add, kExpAddTitleInfo,
            reinterpret_cast<void*>(Hook_AddTitleInfo),
            reinterpret_cast<void*>(Trampoline_AddTitleInfo), 24);
    }
    PluginLog("dash hook AddTitleInfo @ 0x%08lX: %s", addr_add, ok_add ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_tl = false;
    const ULONG addr_tl = ResolveDashFn(kAddrTitleLaunch, kExpTitleLaunch);
    if (addr_tl) {
        ok_tl = metro360::InstallDetour4(
            addr_tl, kExpTitleLaunch,
            reinterpret_cast<void*>(Hook_TitleLaunch),
            reinterpret_cast<void*>(Trampoline_TitleLaunch), 24);
    }
    PluginLog("dash hook TitleLaunch @ 0x%08lX: %s", addr_tl, ok_tl ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_lc = false;
    const ULONG addr_lc = ResolveDashFn(kAddrLaunchContent, kExpLaunchContent);
    if (addr_lc) {
        ok_lc = metro360::InstallDetour4(
            addr_lc, kExpLaunchContent,
            reinterpret_cast<void*>(Hook_LaunchContent),
            reinterpret_cast<void*>(Trampoline_LaunchContent), 24);
    }
    PluginLog("dash hook LaunchContent @ 0x%08lX: %s", addr_lc, ok_lc ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_smt = false;
    const ULONG addr_smt = ResolveDashFn(kAddrStartMetaTask, kExpStartMetaTask);
    if (addr_smt) {
        ok_smt = metro360::InstallDetour4(
            addr_smt, kExpStartMetaTask,
            reinterpret_cast<void*>(Hook_StartMetaTask),
            reinterpret_cast<void*>(Trampoline_StartMetaTask), 24);
    }
    PluginLog("dash hook StartMetaTask @ 0x%08lX: %s", addr_smt, ok_smt ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_fmt = false;
    const ULONG addr_fmt = ResolveDashFn(kAddrFinishMetaTask, kExpFinishMetaTask);
    if (addr_fmt) {
        ok_fmt = metro360::InstallDetour4(
            addr_fmt, kExpFinishMetaTask,
            reinterpret_cast<void*>(Hook_FinishMetaTask),
            reinterpret_cast<void*>(Trampoline_FinishMetaTask), 24);
    }
    PluginLog("dash hook FinishMetaTask @ 0x%08lX: %s", addr_fmt, ok_fmt ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_lua_title = false;
    if (metro360::VerifyBytes4(kAddrLuaKeepAppTitle, kExpLuaKeepAppTitle)) {
        ok_lua_title = metro360::WriteBytes4(kAddrLuaKeepAppTitle, kPatLuaKeepAppTitle);
    }
    PluginLog("patch Lua KeepAppTitle @ 0x%08lX: %s", kAddrLuaKeepAppTitle,
              ok_lua_title ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_lua_boxart = false;
    if (metro360::VerifyBytes4(kAddrLuaBoxartFromImg, kExpLuaBoxartFromImg)) {
        ok_lua_boxart = metro360::WriteBytes4(kAddrLuaBoxartFromImg, kPatLuaBoxartFromImg);
    }
    PluginLog("patch Lua BoxartFromSlotImage @ 0x%08lX: %s", kAddrLuaBoxartFromImg,
              ok_lua_boxart ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_slot = false;
    ULONG slot_cmp_addr = 0;
    if (metro360::VerifyWords(kAddrSlotImageCmp, kExpSlotImageCmp, 4)) {
        slot_cmp_addr = kAddrSlotImageCmp;
    } else if (metro360::VerifyWords(kAddrSlotImageCmp + 0xA00u, kExpSlotImageCmp, 4)) {
        slot_cmp_addr = kAddrSlotImageCmp + 0xA00u;
    } else if (metro360::VerifyWords(kAddrSlotImageCmp - 0xA00u, kExpSlotImageCmp, 4)) {
        slot_cmp_addr = kAddrSlotImageCmp - 0xA00u;
    }
    if (slot_cmp_addr != 0) {
        const ULONG tr = reinterpret_cast<ULONG>(Trampoline_MatchBoxart);
        const ULONG fn = reinterpret_cast<ULONG>(Hook_MatchSlotOrBoxart);
        ULONG stub[5];
        stub[0] = 0x7FC3F378u;                                  // mr r3, r30
        stub[1] = 0x3D600000u | ((fn >> 16) & 0xFFFFu);         // lis r11, hi(fn)
        stub[2] = 0x616B0000u | (fn & 0xFFFFu);                 // ori r11, r11, lo(fn)
        stub[3] = 0x7D6903A6u;                                  // mtctr r11
        stub[4] = 0x4E800420u;                                  // bctr (tail-call returns to cmpwi r3, 0)
        if (metro360::WriteWords(tr, stub, 5)) {
            ULONG call_stub[4];
            call_stub[0] = 0x3D600000u | ((tr >> 16) & 0xFFFFu);
            call_stub[1] = 0x616B0000u | (tr & 0xFFFFu);
            call_stub[2] = 0x7D6903A6u;
            call_stub[3] = 0x4E800421u;                         // bctrl -> LR = slot_cmp_addr + 16
            ok_slot = metro360::WriteWords(slot_cmp_addr, call_stub, 4);
        }
    }
    PluginLog("hook SlotImage/boxart @ 0x%08lX: %s", slot_cmp_addr ? slot_cmp_addr : kAddrSlotImageCmp,
              ok_slot ? "OK" : "FAIL");

    return ok_load || ok_exec || ok_nav || ok_launch || ok_dsb || ok_dgb || ok_dcf || ok_dpl1 || ok_dpl2 ||
           ok_enum || ok_add || ok_tl || ok_lc || ok_smt || ok_fmt || ok_lua_title || ok_lua_boxart || ok_slot;
}

static DWORD WINAPI MonitorThread(LPVOID) {
    LinkMount("metro360:", kPluginDeviceDir);
    LinkMount("hdd1:", kHddRootDevice);
    metro360::LoadAccentFromDisk();
    metro360::InitLibraryInject();
    int lib_cnt = metro360::LoadLibraryFromDisk(true);
    char hex[7];
    metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
    PluginLog("metro360-redux plugin started (build=%u, lang=%lu, ru=%d, accent=#%s, lib=%d)",
              XboxKrnlVersion ? XboxKrnlVersion->Build : 0,
              static_cast<unsigned long>(metro360::GetConsoleLanguageCode()),
              metro360::IsConsoleRussian() ? 1 : 0,
              hex, lib_cnt);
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
        reinterpret_cast<ULONG>(Trampoline_XamPngLoader),
        reinterpret_cast<ULONG>(Trampoline_EnumDeviceContent),
        reinterpret_cast<ULONG>(Trampoline_AddTitleInfo),
        reinterpret_cast<ULONG>(Trampoline_TitleLaunch),
        reinterpret_cast<ULONG>(Trampoline_LaunchContent),
        reinterpret_cast<ULONG>(Trampoline_StartMetaTask),
        reinterpret_cast<ULONG>(Trampoline_FinishMetaTask),
        reinterpret_cast<ULONG>(Trampoline_MatchBoxart)
    };
    (void)keep_t;

    while (g_running) {
        if (!g_xam_hooked && metro360::VerifyWords(kAddrXamSolidBrush, kExpXamSolidBrush, 4)) {
            g_xam_hooked = true;
            InstallXamHooks();
        }
        // Direct RAM signature check works across both Flash and SystemExtPartition dash.xex.
        // Once patched, VerifyWords returns false until dash.xex is reloaded from scratch.
        if (metro360::VerifyWords(kAddrXuiLoadFull, kExpXuiLoadFull, 4)) {
            LinkMount("metro360:", kPluginDeviceDir);
            LinkMount("hdd1:", kHddRootDevice);
            metro360::LoadAccentFromDisk();
            int cnt = metro360::LoadLibraryFromDisk(true);
            PluginLog("[lib] loaded %d items from metro360:\\library.json", cnt);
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
