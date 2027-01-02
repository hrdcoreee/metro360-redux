// metro360-redux - DashLaunch system plugin for stock dash.xex (2.0.17559.0)
//
// Built with open-source xenosworks/xsdk (GCC 15.3, zero Microsoft XDK, zero FPU/VMX).

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "kernel_ext.h"
#include "nt_io.h"
#include "ppc_hook.h"
#include "net_sync.h"
#include "loc_xml.h"
#include "accent.h"
#include "library_inject.h"

extern "C" {
MetroKernelProcs g_krnl = { 0, 0, 0, 0, 0 };
}

namespace metro360 {
volatile uint32_t g_accent_rgb        = kDefaultAccentRgb;
volatile int32_t  g_accent_enabled    = 0;
volatile int32_t  g_accent_target_h10 = 1200;
volatile int32_t  g_accent_s_scale10  = 1024;
volatile int32_t  g_accent_v_scale10  = 1024;

RTL_CRITICAL_SECTION g_lib_cs;
volatile int32_t     g_lib_cs_state   = 0;
volatile int32_t     g_lib_loaded     = 0;
volatile int32_t     g_lib_dirty      = 1;
LibraryItem          g_lib_items[kMaxLibraryItems];
int                  g_lib_count      = 0;
}  // namespace metro360

namespace {

const uint16_t kTargetBuild      = 17559;
const uint32_t kHalRebootRoutine = 0x1u;

// Verified addresses in dash.xex 2.0.17559.0 (base 0x92000000)
const uint32_t kAddrXuiLoadFull       = 0x92201290u;
const uint32_t kAddrExecEpix          = 0x92323FF0u;
const uint32_t kAddrNavLocalGate      = 0x92324328u;
const uint32_t kAddrLaunchLocGate     = 0x923232D0u;

const uint32_t kAddrDashSolidBrush    = 0x9221D210u;
const uint32_t kAddrDashGradBrush     = 0x92220260u;
const uint32_t kAddrDashColorFactor   = 0x9221B0D8u;
const uint32_t kAddrDashPngLoader1    = 0x92880658u;
const uint32_t kAddrDashPngLoader2    = 0x9226E848u;

// Verified addresses in dash.xex 2.0.17559.0 SystemExtPartition (Flash dash.xex = +0xA00)
const uint32_t kAddrEnumDeviceContent = 0x92263F40u;
const uint32_t kAddrInsertSortedEntry = 0x922605C8u;
const uint32_t kAddrAddTitleInfo      = 0x922BDBA0u;
const uint32_t kAddrTitleGetData      = 0x922C0D28u;
const uint32_t kAddrTitleLaunch       = 0x922C0EF0u;
const uint32_t kAddrLaunchContent     = 0x92188E60u;
const uint32_t kAddrStartMetaTask     = 0x922C5448u;
const uint32_t kAddrFinishMetaTask    = 0x922C6978u;

const uint32_t kExpEnumDeviceContent[4] = { 0x7D8802A6u, 0x4BF342D5u, 0x9421FF60u, 0x7C7D1B78u };
const uint32_t kExpInsertSortedEntry[4] = { 0x7D8802A6u, 0x4BF37C55u, 0x9421FF70u, 0x81630004u };
const uint32_t kExpAddTitleInfo[4]      = { 0x7D8802A6u, 0x9181FFF8u, 0xFBC1FFE8u, 0xFBE1FFF0u };
const uint32_t kExpTitleGetData[4]      = { 0x80C30454u, 0x38600000u, 0x2B060000u, 0x4D9A0020u };
const uint32_t kExpTitleLaunch[4]       = { 0x7D8802A6u, 0x4BED7329u, 0x9421FC90u, 0x7C7F1B78u };
const uint32_t kExpLaunchContent[4]     = { 0x7D8802A6u, 0x4800F3C1u, 0x9421FE70u, 0x816301FCu };
const uint32_t kExpStartMetaTask[4]     = { 0x7D8802A6u, 0x9181FFF8u, 0xFBC1FFE8u, 0xFBE1FFF0u };
const uint32_t kExpFinishMetaTask[4]    = { 0x7D8802A6u, 0x4BED1899u, 0x9421FF60u, 0x81630244u };

// Verified addresses in xam.xex 2.0.17559.0 (base 0x815F0000)
const uint32_t kAddrXamSolidBrush     = 0x8177DF20u;
const uint32_t kAddrXamGradBrush      = 0x81781458u;
const uint32_t kAddrXamColorFactor    = 0x8177BEF0u;
const uint32_t kAddrXamPngLoader      = 0x817851B8u;

const uint32_t kFmtLinA8R8G8B8        = 0x18280086u;

// fPos stored as raw IEEE-754 bits so copying stops never touches FPU registers.
struct MetroGradientStop {
    uint32_t dwColor;
    uint32_t fPosBits;
};

struct MetroImageInfo {
    uint32_t Width;
    uint32_t Height;
    uint32_t Depth;
    uint32_t MipLevels;
    uint32_t ImageFileFormat;
    uint32_t Format;
    uint32_t ResourceType;
};

const uint32_t kExpXuiLoadFull[4]     = { 0x7D8802A6u, 0x4BF97985u, 0x9421FF40u, 0x3D609299u };
const uint32_t kExpExecEpix[4]        = { 0x7D8802A6u, 0x4BE74C2Du, 0x9421FC50u, 0x7C7C1B78u };
const uint32_t kExpDashSolidBrush[4]  = { 0x7D8802A6u, 0x4BF7BA19u, 0x9421FF90u, 0x3BE00000u };
const uint32_t kExpDashGradBrush[4]   = { 0x7D8802A6u, 0x4BF789BDu, 0x9421FF70u, 0x3FC09299u };
const uint32_t kExpDashColorFactor[4] = { 0x7D8802A6u, 0x9181FFF8u, 0x9421FFA0u, 0x81630120u };
const uint32_t kExpDashPngLoader1[4]  = { 0x7D8802A6u, 0x4B9185C9u, 0x9421FF70u, 0x3BE00000u };
const uint32_t kExpDashPngLoader2[4]  = { 0x7D8802A6u, 0x4BF2A3D9u, 0x9421FF70u, 0x3BE00000u };

const uint32_t kExpXamSolidBrush[4]   = { 0x7D8802A6u, 0x4BFAF4A9u, 0x9421FF90u, 0x3BE00000u };
const uint32_t kExpXamGradBrush[4]    = { 0x7D8802A6u, 0x4BFABF65u, 0x9421FF70u, 0x3FC081ACu };
const uint32_t kExpXamColorFactor[4]  = { 0x7D8802A6u, 0x9181FFF8u, 0x9421FFA0u, 0x81630120u };
const uint32_t kExpXamPngLoader[4]    = { 0x7D8802A6u, 0x4BFA8209u, 0x9421FF70u, 0x3BE00000u };

const uint32_t kExpNavLocalGate       = 0x4082FFD4u;
const uint32_t kPatNavLocalGate       = 0x4BFFFFD4u;
const uint32_t kExpLaunchLocGate      = 0x41820198u;
const uint32_t kPatLaunchLocGate      = 0x60000000u;

const uint32_t kAddrLuaKeepAppTitle   = 0x92F96046u;
const uint8_t  kExpLuaKeepAppTitle[4] = { 0x8Bu, 0xC6u, 0x02u, 0x09u };
const uint8_t  kPatLuaKeepAppTitle[4] = { 0x80u, 0x06u, 0xC0u, 0x16u };

const uint32_t kAddrLuaBoxartFromImg  = 0x92FB7943u;
const uint8_t  kExpLuaBoxartFromImg[4] = { 0x00u, 0x01u, 0x41u, 0x81u };
const uint8_t  kPatLuaBoxartFromImg[4] = { 0x00u, 0xC7u, 0xC1u, 0x86u };

const uint32_t kAddrSlotImageCmp      = 0x928AE628u;
const uint32_t kExpSlotImageCmp[4]    = { 0x3D609212u, 0x7FC3F378u, 0x388B6A40u, 0x4BAC29A5u };

const char* const kPluginDeviceDir    = "\\Device\\Harddisk0\\Partition1\\Plugins\\metro360";
const char* const kHddRootDevice      = "\\Device\\Harddisk0\\Partition1";
const char* const kUsb0RootDevice     = "\\Device\\Mass0";
const char* const kLogPath            = "metro360:\\metro360.log";
const char* const kCustomHomePath     = "metro360:\\dashhome.xml";
const char* const kActiveLayoutPath   = "metro360:\\active_layout.txt";

typedef int32_t (*XuiLoadFullFn)(const XWCHAR* uri, void* out_ptr, uint32_t arg3);
typedef int32_t (*ExecEpixFn)(void* self, void* params, uint32_t cmd_id, uint32_t arg4, uint32_t arg5);
typedef int32_t (*XuiCreateSolidBrushFn)(uint32_t dwColor, void** phBrush);
typedef int32_t (*XuiCreateGradBrushFn)(uint32_t type, int32_t nNumStops, const MetroGradientStop* pStops, void** phBrush);
typedef int32_t (*XuiSetColorFactorFn)(void* self, uint32_t dwColorFactor);
typedef int32_t (*XuiPngLoaderFn)(void* pDevice, const XWCHAR* szFileName, MetroImageInfo* pImageInfo, void** ppTex);
typedef void    (*EnumDeviceContentFn)(void* mgr, void* devInfo, uint32_t flags);
typedef int32_t (*InsertSortedEntryFn)(void* sortedArr, const void* entry512);
typedef int32_t (*AddTitleInfoFn)(void* mgr, void* ti);
typedef void*   (*TitleGetDataFn)(void* ti);
typedef int32_t (*TitleLaunchFn)(void* ti, uint32_t dwUserIndex, uint32_t arg3, uint32_t arg4);
typedef uint32_t (*LaunchContentFn)(void* pContent512, const char* szXexName, void* pLaunchData, uint32_t dwLaunchDataSize);
typedef int32_t (*MetaTaskFn)(void* task, uint8_t* pDone);
typedef XWCHAR* (*TitleGetImagePathVFn)(void* ti);

static volatile int32_t    g_running              = 1;
static bool                g_xam_hooked           = false;
static InsertSortedEntryFn g_fn_InsertSortedEntry = 0;
static TitleGetDataFn      g_fn_TitleGetData      = 0;

#define DEFINE_TRAMPOLINE(name) \
    __attribute__((noinline, noclone, used)) static void name(void) { \
        __asm__ volatile(".rept 24\n\t.long 0x60000000\n\t.endr"); \
    }

DEFINE_TRAMPOLINE(Trampoline_XuiLoadFull)
DEFINE_TRAMPOLINE(Trampoline_ExecEpix)
DEFINE_TRAMPOLINE(Trampoline_DashSolidBrush)
DEFINE_TRAMPOLINE(Trampoline_DashGradBrush)
DEFINE_TRAMPOLINE(Trampoline_DashColorFactor)
DEFINE_TRAMPOLINE(Trampoline_DashPngLoader1)
DEFINE_TRAMPOLINE(Trampoline_DashPngLoader2)
DEFINE_TRAMPOLINE(Trampoline_XamSolidBrush)
DEFINE_TRAMPOLINE(Trampoline_XamGradBrush)
DEFINE_TRAMPOLINE(Trampoline_XamColorFactor)
DEFINE_TRAMPOLINE(Trampoline_XamPngLoader)
DEFINE_TRAMPOLINE(Trampoline_EnumDeviceContent)
DEFINE_TRAMPOLINE(Trampoline_AddTitleInfo)
DEFINE_TRAMPOLINE(Trampoline_TitleLaunch)
DEFINE_TRAMPOLINE(Trampoline_LaunchContent)
DEFINE_TRAMPOLINE(Trampoline_StartMetaTask)
DEFINE_TRAMPOLINE(Trampoline_FinishMetaTask)
DEFINE_TRAMPOLINE(Trampoline_MatchBoxart)

static void PluginLog(const char* fmt, ...) {
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(msg, static_cast<uint32_t>(sizeof(msg) - 1), fmt, ap);
    va_end(ap);
    msg[sizeof(msg) - 1] = '\0';

    DbgPrint("[metro360] %s\n", msg);

    char line[560];
    int len = PluginSnprintf(line, sizeof(line), "[%u] %s\r\n", PluginTickMs(), msg);
    if (len > 0) {
        metro360::NtAppendBytes(kLogPath, line, static_cast<uint32_t>(len));
    }
}

static void NarrowW(const XWCHAR* in, char* out, size_t out_size) {
    if (!in) {
        PluginSnprintf(out, out_size, "(null)");
        return;
    }
    size_t i = 0;
    for (; i + 1 < out_size && in[i] != 0; ++i) {
        out[i] = (in[i] < 0x80) ? static_cast<char>(in[i]) : '?';
    }
    out[i] = '\0';
}

static bool StartsWithInsensitiveW(const XWCHAR* s, const XWCHAR* prefix) {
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

static bool EqualsInsensitiveW(const XWCHAR* a, const XWCHAR* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        XWCHAR ca = *a++;
        XWCHAR cb = *b++;
        if (ca >= u'A' && ca <= u'Z') ca = static_cast<XWCHAR>(ca - u'A' + u'a');
        if (cb >= u'A' && cb <= u'Z') cb = static_cast<XWCHAR>(cb - u'A' + u'a');
        if (ca != cb) return false;
    }
    return *a == 0 && *b == 0;
}

static bool ContainsInsensitiveA(const char* haystack, const char* needle) {
    if (!haystack || !needle) return false;
    const size_t nlen = strlen(needle);
    for (const char* p = haystack; *p; ++p) {
        if (PluginStrnicmp(p, needle, nlen) == 0) return true;
    }
    return false;
}

static void LinkMount(const char* drive_name, const char* target_device) {
    char sys_link[64];
    char usr_link[64];
    PluginSnprintf(sys_link, sizeof(sys_link), "\\System??\\%s", drive_name);
    PluginSnprintf(usr_link, sizeof(usr_link), "\\??\\%s", drive_name);

    ANSI_STRING dev = metro360::NtMakeAnsi(target_device);
    ANSI_STRING ulnk = metro360::NtMakeAnsi(usr_link);
    ObDeleteSymbolicLink(&ulnk);
    ObCreateSymbolicLink(&ulnk, &dev);

    ANSI_STRING slnk = metro360::NtMakeAnsi(sys_link);
    ObDeleteSymbolicLink(&slnk);
    ObCreateSymbolicLink(&slnk, &dev);
}

static bool ReadMsvcWString(const void* wstr_obj, char* out_ascii, size_t out_size) {
    if (!out_ascii || out_size == 0) return false;
    out_ascii[0] = '\0';
    if (!wstr_obj || !MmIsAddressValid(const_cast<void*>(wstr_obj))) return false;
    if (!MmIsAddressValid(const_cast<char*>(static_cast<const char*>(wstr_obj)) + 23)) return false;

    const uint8_t* p = static_cast<const uint8_t*>(wstr_obj);
    uint32_t len = 0, cap = 0;
    memcpy(&len, p + 16, 4);
    memcpy(&cap, p + 20, 4);
    if (len == 0 || len > 512) return false;

    const XWCHAR* wptr = 0;
    if (cap >= 8) {
        memcpy(&wptr, p + 0, 4);
    } else {
        wptr = reinterpret_cast<const XWCHAR*>(p + 0);
    }
    if (!wptr || !MmIsAddressValid(const_cast<XWCHAR*>(wptr))) return false;

    size_t n = static_cast<size_t>(len);
    if (n >= out_size) n = out_size - 1;
    for (size_t i = 0; i < n; ++i) {
        if (!MmIsAddressValid(const_cast<XWCHAR*>(wptr + i))) {
            n = i;
            break;
        }
        const XWCHAR ch = wptr[i];
        if (ch == 0) {
            n = i;
            break;
        }
        out_ascii[i] = (ch < 0x80) ? static_cast<char>(ch) : '?';
    }
    out_ascii[n] = '\0';
    return n > 0;
}

static int32_t Hook_XuiLoadFull(const XWCHAR* uri, void* out_ptr, uint32_t arg3) {
    XuiLoadFullFn orig = reinterpret_cast<XuiLoadFullFn>(Trampoline_XuiLoadFull);
    if (!uri) return orig(uri, out_ptr, arg3);

    char narrow[256];
    NarrowW(uri, narrow, sizeof(narrow));

    if (EqualsInsensitiveW(uri, reinterpret_cast<const XWCHAR*>(u"epix://dashhome-offline.xml")) ||
        EqualsInsensitiveW(uri, reinterpret_cast<const XWCHAR*>(u"epix://dashhome.xml"))) {
        if (metro360::NtFileExists(kCustomHomePath)) {
            const bool is_ru = metro360::IsConsoleRussian();
            const char* loc_path = "metro360:\\dashhome_loc.xml";
            const XWCHAR* target = reinterpret_cast<const XWCHAR*>(u"file://metro360:/dashhome.xml");
            if (metro360::TranslateManifestXml(kCustomHomePath, loc_path, is_ru)) {
                target = reinterpret_cast<const XWCHAR*>(u"file://metro360:/dashhome_loc.xml");
            }
            int32_t hr = orig(target, out_ptr, arg3);
            PluginLog("redirect '%s' (ru=%d) -> hr=0x%08X", narrow, is_ru ? 1 : 0, hr);
            return hr;
        }
        PluginLog("custom dashhome.xml not found, using stock '%s'", narrow);
    }

    if (StartsWithInsensitiveW(uri, reinterpret_cast<const XWCHAR*>(u"epix://metro360_"))) {
        const bool is_ru = metro360::IsConsoleRussian();
        XWCHAR rewritten[260];
        const XWCHAR* prefix = reinterpret_cast<const XWCHAR*>(u"file://metro360:/");
        const size_t plen = XWcsLen(prefix);
        const XWCHAR* rest = uri + 16;
        size_t rlen = XWcsLen(rest);
        if (plen + rlen < 250) {
            if (!is_ru && EqualsInsensitiveW(rest, reinterpret_cast<const XWCHAR*>(u"layouts.xml"))) {
                if (metro360::NtFileExists("metro360:\\layouts_en.xml")) {
                    rest = reinterpret_cast<const XWCHAR*>(u"layouts_en.xml");
                } else if (metro360::TranslateManifestXml("metro360:\\layouts.xml", "metro360:\\layouts_loc.xml", false)) {
                    rest = reinterpret_cast<const XWCHAR*>(u"layouts_loc.xml");
                }
            } else if (!is_ru && EqualsInsensitiveW(rest, reinterpret_cast<const XWCHAR*>(u"store.xml"))) {
                if (metro360::NtFileExists("metro360:\\store_en.xml")) {
                    rest = reinterpret_cast<const XWCHAR*>(u"store_en.xml");
                } else if (metro360::TranslateManifestXml("metro360:\\store.xml", "metro360:\\store_loc.xml", false)) {
                    rest = reinterpret_cast<const XWCHAR*>(u"store_loc.xml");
                }
            } else if (!is_ru && StartsWithInsensitiveW(rest, reinterpret_cast<const XWCHAR*>(u"previews/")) && rlen > 13) {
                char narrow_rest[200];
                NarrowW(rest + 9, narrow_rest, sizeof(narrow_rest));
                size_t nlen = strlen(narrow_rest);
                if (nlen > 4 && PluginStricmp(narrow_rest + nlen - 4, ".jpg") == 0) {
                    narrow_rest[nlen - 4] = '\0';
                    char en_hdd[220];
                    PluginSnprintf(en_hdd, sizeof(en_hdd), "metro360:\\previews\\%s_en.jpg", narrow_rest);
                    if (metro360::NtFileExists(en_hdd)) {
                        char en_ascii[260];
                        PluginSnprintf(en_ascii, sizeof(en_ascii), "file://metro360:/previews/%s_en.jpg", narrow_rest);
                        XWCHAR en_uri[260];
                        XWcsCpyAscii(en_uri, 260, en_ascii);
                        int32_t hr = orig(en_uri, out_ptr, arg3);
                        PluginLog("redirect EN preview '%s' (hr=0x%08X)", narrow, hr);
                        return hr;
                    }
                }
            }
            XWcsCpy(rewritten, 260, prefix);
            XWcsCpy(rewritten + plen, 260 - plen, rest);
            int32_t hr = orig(rewritten, out_ptr, arg3);
            char narrow_dst[260];
            NarrowW(rewritten, narrow_dst, sizeof(narrow_dst));
            PluginLog("redirect '%s' -> '%s' (hr=0x%08X)", narrow, narrow_dst, hr);
            return hr;
        }
    }

    if (StartsWithInsensitiveW(uri, reinterpret_cast<const XWCHAR*>(u"metro360://"))) {
        XWCHAR rewritten[260];
        const XWCHAR* prefix = reinterpret_cast<const XWCHAR*>(u"file://metro360:/");
        const size_t plen = XWcsLen(prefix);
        const XWCHAR* rest = uri + 11;
        size_t rlen = XWcsLen(rest);
        if (plen + rlen < 259) {
            XWcsCpy(rewritten, 260, prefix);
            XWcsCpy(rewritten + plen, 260 - plen, rest);
            int32_t hr = orig(rewritten, out_ptr, arg3);
            PluginLog("rewrite '%s' -> file://metro360:/... (hr=0x%08X)", narrow, hr);
            return hr;
        }
    }

    {
        XWCHAR cov_uri[260];
        if (metro360::ResolveCoverUriFromBoxartUrl(uri, cov_uri)) {
            int32_t hr = orig(cov_uri, out_ptr, arg3);
            char narrow_cov[260];
            NarrowW(cov_uri, narrow_cov, sizeof(narrow_cov));
            PluginLog("[lib] boxart '%s' -> '%s' (hr=0x%08X)", narrow, narrow_cov, hr);
            return hr;
        }
    }

    int32_t hr = orig(uri, out_ptr, arg3);
    if (ContainsInsensitiveA(narrow, ".xml") ||
        ContainsInsensitiveA(narrow, "epix://") ||
        ContainsInsensitiveA(narrow, "metro360:/covers/")) {
        PluginLog("XuiLoadFull('%s') -> 0x%08X", narrow, hr);
    }
    return hr;
}

static bool IsSafeXmlName(const char* name) {
    if (!name) return false;
    const size_t len = strlen(name);
    if (len < 5 || len > 64) return false;
    if (PluginStricmp(name + len - 4, ".xml") != 0) return false;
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

static bool CopyFileAtomicA(const char* src_path, const char* dst_path) {
    HANDLE hSrc = metro360::NtOpenRead(src_path);
    if (!hSrc) return false;
    uint32_t sz = 0;
    if (!metro360::NtGetFileSize(hSrc, &sz) || sz == 0 || sz >= 2u * 1024u * 1024u) {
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
    if (rok) ok = metro360::NtWriteAtomic(dst_path, buf, sz);
    SysFree(buf);
    return ok;
}

static void WriteTextFileA(const char* path, const char* text) {
    if (!path || !text) return;
    metro360::NtWriteAtomic(path, text, static_cast<uint32_t>(strlen(text)));
}

static int32_t Hook_ExecEpix(void* self, void* params, uint32_t cmd_id, uint32_t arg4, uint32_t arg5) {
    ExecEpixFn orig = reinterpret_cast<ExecEpixFn>(Trampoline_ExecEpix);
    char param1[260];
    param1[0] = '\0';
    if (params && MmIsAddressValid(params)) {
        ReadMsvcWString(static_cast<const char*>(params) + 40, param1, sizeof(param1));
    }
    PluginLog("ExecEpix(cmd_id=0x%02X, param='%s')", cmd_id, param1);

    if (cmd_id == 0x1Bu && param1[0] != '\0') {
        if (PluginStricmp(param1, "@reboot") == 0) {
            PluginLog("Rebooting console via HalReturnToFirmware(HalRebootRoutine)");
            if (g_krnl.hal_return_to_firmware) g_krnl.hal_return_to_firmware(kHalRebootRoutine);
            return 0;
        }
        if (PluginStricmp(param1, "@reload") == 0) {
            PluginLog("Reloading dash.xex via XamLoaderLaunchTitle");
            XamLoaderLaunchTitle("", 0);
            return 0;
        }
        if (PluginStrnicmp(param1, "@layout:", 8) == 0) {
            const char* fname = param1 + 8;
            if (!IsSafeXmlName(fname)) {
                PluginLog("layout switch rejected unsafe filename: '%s'", fname);
                return 0;
            }
            LinkMount("metro360:", kPluginDeviceDir);
            char src[160];
            PluginSnprintf(src, sizeof(src), "metro360:\\layouts\\%s", fname);
            if (!CopyFileAtomicA(src, kCustomHomePath)) {
                PluginLog("layout switch FAILED copying '%s' -> '%s'", src, kCustomHomePath);
                return 0;
            }
            WriteTextFileA(kActiveLayoutPath, fname);
            PluginLog("layout switched to '%s', reloading dash.xex...", fname);
            XamLoaderLaunchTitle("", 0);
            return 0;
        }
        if (PluginStrnicmp(param1, "@accent:", 8) == 0) {
            uint32_t rgb = metro360::kDefaultAccentRgb;
            if (!metro360::ParseHexRgb(param1 + 8, &rgb)) {
                PluginLog("accent switch rejected invalid hex: '%s'", param1 + 8);
                return 0;
            }
            LinkMount("metro360:", kPluginDeviceDir);
            if (!metro360::SaveAccentToDisk(rgb)) {
                PluginLog("accent switch FAILED saving '#%06X'", rgb);
                return 0;
            }
            PluginLog("accent switched to #%06X, reloading dash.xex...", rgb);
            XamLoaderLaunchTitle("", 0);
            return 0;
        }
        if (PluginStrnicmp(param1, "@edit:", 6) == 0) {
            const char* mode = param1 + 6;
            const char* target_mode = (PluginStricmp(mode, "apps") == 0) ? "apps" : "games";
            LinkMount("metro360:", kPluginDeviceDir);
            LinkMount("hdd1:", kHddRootDevice);
            WriteTextFileA("metro360:\\editor_mode.txt", target_mode);
            PluginLog("opening library editor in '%s' mode...", target_mode);
            XamLoaderLaunchTitle("hdd1:\\Plugins\\metro360\\editor\\MetroLayoutEditor.xex", 0);
            return 0;
        }
        if (PluginStrnicmp(param1, "@stfs:", 6) == 0) {
            const char* raw_path = param1 + 6;
            char nt_path[280];
            if (PluginStrnicmp(raw_path, "hdd1:\\", 6) == 0) {
                PluginSnprintf(nt_path, sizeof(nt_path), "%s\\%s", kHddRootDevice, raw_path + 6);
            } else if (PluginStrnicmp(raw_path, "hdd:\\", 5) == 0) {
                PluginSnprintf(nt_path, sizeof(nt_path), "%s\\%s", kHddRootDevice, raw_path + 5);
            } else if (PluginStrnicmp(raw_path, "usb0:\\", 6) == 0) {
                PluginSnprintf(nt_path, sizeof(nt_path), "%s\\%s", kUsb0RootDevice, raw_path + 6);
            } else {
                PluginSnprintf(nt_path, sizeof(nt_path), "%s", raw_path);
            }

            typedef uint32_t (*XamLaunchFromFileFn)(const char* pkg_path, const char* xex_name, uint32_t flags);
            XamLaunchFromFileFn launch_fn = reinterpret_cast<XamLaunchFromFileFn>(ResolveXamProc(0x257));
            if (!launch_fn) {
                PluginLog("STFS launch failed: ResolveXamProc(0x257) returned NULL");
                return 0;
            }
            PluginLog("Launching STFS package: '%s'", nt_path);
            uint32_t rc = launch_fn(nt_path, "default.xex", 0);
            PluginLog("XamContentLaunchImageFromFileInternal -> 0x%08X", rc);
            return 0;
        }
        LinkMount("hdd1:", kHddRootDevice);
        LinkMount("usb0:", kUsb0RootDevice);
        PluginLog("Launching XEX: '%s'", param1);
        XamLoaderLaunchTitle(param1, 0);
        return 0;
    }

    return orig(self, params, cmd_id, arg4, arg5);
}

static int32_t ForwardGradBrush(XuiCreateGradBrushFn orig, uint32_t type, int32_t nNumStops, const MetroGradientStop* pStops, void** phBrush) {
    if (metro360::g_accent_enabled && nNumStops > 0 && nNumStops <= 32 && pStops &&
        MmIsAddressValid(const_cast<MetroGradientStop*>(pStops))) {
        MetroGradientStop copy[32];
        for (int32_t i = 0; i < nNumStops; ++i) {
            copy[i].dwColor  = metro360::RemapAccentArgb(pStops[i].dwColor);
            copy[i].fPosBits = pStops[i].fPosBits;
        }
        return orig(type, nNumStops, copy, phBrush);
    }
    return orig(type, nNumStops, pStops, phBrush);
}

static int32_t ForwardPngLoader(XuiPngLoaderFn orig, void* pDevice, const XWCHAR* szFileName, MetroImageInfo* pImageInfo, void** ppTex) {
    if (!metro360::g_accent_enabled) {
        return orig(pDevice, szFileName, pImageInfo, ppTex);
    }
    MetroImageInfo local_info;
    memset(&local_info, 0, sizeof(local_info));
    MetroImageInfo* use_info = pImageInfo ? pImageInfo : &local_info;
    int32_t hr = orig(pDevice, szFileName, use_info, ppTex);
    if (hr >= 0 && ppTex && *ppTex && use_info->Format == kFmtLinA8R8G8B8 &&
        metro360::IsSystemUiPngUri(szFileName)) {
        metro360::RecolorLinearPngTexture(pDevice, *ppTex, use_info->Width, use_info->Height);
    }
    return hr;
}

static int32_t Hook_DashSolidBrush(uint32_t dwColor, void** phBrush) {
    return reinterpret_cast<XuiCreateSolidBrushFn>(Trampoline_DashSolidBrush)(
        metro360::RemapAccentArgb(dwColor), phBrush);
}
static int32_t Hook_DashGradBrush(uint32_t type, int32_t nNumStops, const MetroGradientStop* pStops, void** phBrush) {
    return ForwardGradBrush(reinterpret_cast<XuiCreateGradBrushFn>(Trampoline_DashGradBrush), type, nNumStops, pStops, phBrush);
}
static int32_t Hook_DashColorFactor(void* self, uint32_t dwColorFactor) {
    return reinterpret_cast<XuiSetColorFactorFn>(Trampoline_DashColorFactor)(
        self, metro360::RemapAccentArgb(dwColorFactor));
}
static int32_t Hook_DashPngLoader1(void* pDevice, const XWCHAR* szFileName, MetroImageInfo* pImageInfo, void** ppTex) {
    return ForwardPngLoader(reinterpret_cast<XuiPngLoaderFn>(Trampoline_DashPngLoader1), pDevice, szFileName, pImageInfo, ppTex);
}
static int32_t Hook_DashPngLoader2(void* pDevice, const XWCHAR* szFileName, MetroImageInfo* pImageInfo, void** ppTex) {
    return ForwardPngLoader(reinterpret_cast<XuiPngLoaderFn>(Trampoline_DashPngLoader2), pDevice, szFileName, pImageInfo, ppTex);
}

static int32_t Hook_XamSolidBrush(uint32_t dwColor, void** phBrush) {
    return reinterpret_cast<XuiCreateSolidBrushFn>(Trampoline_XamSolidBrush)(
        metro360::RemapAccentArgb(dwColor), phBrush);
}
static int32_t Hook_XamGradBrush(uint32_t type, int32_t nNumStops, const MetroGradientStop* pStops, void** phBrush) {
    return ForwardGradBrush(reinterpret_cast<XuiCreateGradBrushFn>(Trampoline_XamGradBrush), type, nNumStops, pStops, phBrush);
}
static int32_t Hook_XamColorFactor(void* self, uint32_t dwColorFactor) {
    return reinterpret_cast<XuiSetColorFactorFn>(Trampoline_XamColorFactor)(
        self, metro360::RemapAccentArgb(dwColorFactor));
}
static int32_t Hook_XamPngLoader(void* pDevice, const XWCHAR* szFileName, MetroImageInfo* pImageInfo, void** ppTex) {
    return ForwardPngLoader(reinterpret_cast<XuiPngLoaderFn>(Trampoline_XamPngLoader), pDevice, szFileName, pImageInfo, ppTex);
}

static uint32_t ResolveDashFn(uint32_t live_addr, const uint32_t expected[4]) {
    if (metro360::VerifyWords(live_addr, expected, 4)) return live_addr;
    const uint32_t flash_addr = live_addr + 0xA00u;
    if (metro360::VerifyWords(flash_addr, expected, 4)) return flash_addr;
    return 0;
}

static bool LaunchCustomTarget(const char* raw_launch, const char* via) {
    if (!raw_launch || raw_launch[0] == '\0') return false;
    LinkMount("hdd1:", kHddRootDevice);
    LinkMount("usb0:", kUsb0RootDevice);
    if (PluginStrnicmp(raw_launch, "@stfs:", 6) == 0) {
        const char* raw_path = raw_launch + 6;
        char nt_path[280];
        if (PluginStrnicmp(raw_path, "hdd1:\\", 6) == 0) {
            PluginSnprintf(nt_path, sizeof(nt_path), "%s\\%s", kHddRootDevice, raw_path + 6);
        } else if (PluginStrnicmp(raw_path, "hdd:\\", 5) == 0) {
            PluginSnprintf(nt_path, sizeof(nt_path), "%s\\%s", kHddRootDevice, raw_path + 5);
        } else if (PluginStrnicmp(raw_path, "usb0:\\", 6) == 0) {
            PluginSnprintf(nt_path, sizeof(nt_path), "%s\\%s", kUsb0RootDevice, raw_path + 6);
        } else {
            PluginSnprintf(nt_path, sizeof(nt_path), "%s", raw_path);
        }
        typedef uint32_t (*XamLaunchFromFileFn)(const char* pkg_path, const char* xex_name, uint32_t flags);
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
    XamLoaderLaunchTitle(raw_launch, 0);
    return true;
}

static void Hook_EnumDeviceContent(void* mgr, void* devInfo, uint32_t flags) {
    EnumDeviceContentFn orig = reinterpret_cast<EnumDeviceContentFn>(Trampoline_EnumDeviceContent);
    orig(mgr, devInfo, flags);

    if (!devInfo || !g_fn_InsertSortedEntry) return;
    if (!g_krnl.ex_acquire_rw_exclusive || !g_krnl.ex_release_rw) return;
    if (!MmIsAddressValid(devInfo) || !MmIsAddressValid(static_cast<uint8_t*>(devInfo) + 560)) return;

    uint8_t* dev = static_cast<uint8_t*>(devInfo);
    uint32_t dev_id = 0, dev_type = 0;
    memcpy(&dev_id, dev + 256, 4);
    memcpy(&dev_type, dev + 260, 4);
    if ((dev_type & 0x1Fu) != 1u || dev_id == 0) return;

    metro360::LoadLibraryFromDisk(false);

    uint8_t* sorted_arr = dev + 504;
    void* rwlock        = dev + 520;
    bool already[metro360::kMaxLibraryItems];
    memset(already, 0, sizeof(already));

    int inj_games = 0, inj_apps = 0, total_after = 0;

    g_krnl.ex_acquire_rw_exclusive(rwlock);

    uint8_t* base_ptr = 0;
    int32_t cur_cnt = 0;
    memcpy(&base_ptr, sorted_arr + 0, 4);
    memcpy(&cur_cnt, sorted_arr + 8, 4);

    RtlEnterCriticalSection(&metro360::g_lib_cs);

    if (base_ptr && MmIsAddressValid(base_ptr) && cur_cnt > 0 && cur_cnt <= 2048) {
        for (int32_t e = 0; e < cur_cnt; ++e) {
            uint8_t* entry = base_ptr + static_cast<size_t>(e) * 512u;
            if (!MmIsAddressValid(entry) || !MmIsAddressValid(entry + 511)) break;
            const char* fn = reinterpret_cast<const char*>(entry + 264);
            uint32_t tid = 0;
            memcpy(&tid, entry + 320, 4);

            if (strncmp(fn, "M360_", 5) == 0) {
                for (int i = 0; i < metro360::g_lib_count; ++i) {
                    if (!metro360::g_lib_items[i].is_stfs &&
                        PluginStricmp(metro360::g_lib_items[i].marker, fn) == 0) {
                        already[i] = true;
                        break;
                    }
                }
            } else if (tid != 0) {
                for (int i = 0; i < metro360::g_lib_count; ++i) {
                    if (metro360::g_lib_items[i].is_stfs &&
                        metro360::g_lib_items[i].orig_tid == tid &&
                        metro360::g_lib_items[i].title_w[0] != 0) {
                        metro360::LibWcsCopySafe(reinterpret_cast<XWCHAR*>(entry + 8), 64,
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

        uint8_t buf[512];
        memset(buf, 0, sizeof(buf));
        uint32_t ctype = it.is_app ? metro360::kContentTypeApp : metro360::kContentTypeGod;
        uint32_t cat   = it.is_app ? metro360::kAppCategoryApps : 0u;
        uint32_t zero  = 0u;
        memcpy(buf + 0,   &dev_id, 4);
        memcpy(buf + 4,   &ctype, 4);
        metro360::LibWcsCopySafe(reinterpret_cast<XWCHAR*>(buf + 8), 64, it.title_w);
        metro360::LibStrCopy(reinterpret_cast<char*>(buf + 264), 42, it.marker);
        memcpy(buf + 308, &cat, 4);
        memcpy(buf + 320, &it.effective_tid, 4);
        memcpy(buf + 508, &zero, 4);

        int32_t rc = g_fn_InsertSortedEntry(sorted_arr, buf);
        if (rc != -1) {
            if (it.is_app) inj_apps++;
            else inj_games++;
        }
    }

    RtlLeaveCriticalSection(&metro360::g_lib_cs);
    memcpy(&total_after, sorted_arr + 8, 4);

    g_krnl.ex_release_rw(rwlock);

    PluginLog("[lib] injected %d games, %d apps into HDD GameLibrary (total entries=%d)",
              inj_games, inj_apps, total_after);
}

static int32_t Hook_MatchSlotOrBoxart(const char* key) {
    if (!key) return 1;
    if (strcmp(key, "SlotImage") == 0) return 0;
    if (strcmp(key, "boxart") == 0) return 0;
    return 1;
}

static bool ApplyTitleCustomizations(void* ti, const char* marker, bool allow_fallback_icon) {
    if (!ti || !MmIsAddressValid(ti) || !MmIsAddressValid(static_cast<uint8_t*>(ti) + 9308 + 127)) {
        return false;
    }
    uint8_t* t = static_cast<uint8_t*>(ti);
    uint32_t tid = 0;
    memcpy(&tid, t + 8, 4);
    const bool is_marker = metro360::LibIsMarker(marker);
    const bool is_app = is_marker && metro360::FindIsAppByMarker(marker);

    if (is_app) {
        uint32_t cat = metro360::kAppCategoryApps;
        memcpy(t + 1076, &cat, 4);
    }

    XWCHAR custom_name[64];
    if (metro360::FindTitleOverride(tid, marker, custom_name)) {
        metro360::LibWcsCopySafe(reinterpret_cast<XWCHAR*>(t + 9308), 64, custom_name);
    }

    XWCHAR cov_uri[260];
    bool has_cover = metro360::ResolveCoverUriForTitle(tid, marker, cov_uri);
    if (has_cover) {
        metro360::LibWcsCopySafe(reinterpret_cast<XWCHAR*>(t + 536), 260, cov_uri);
        void** vt = *reinterpret_cast<void***>(t);
        if (vt && MmIsAddressValid(vt) && MmIsAddressValid(vt + 2) && vt[2] && MmIsAddressValid(vt[2])) {
            TitleGetImagePathVFn get_img_buf = reinterpret_cast<TitleGetImagePathVFn>(vt[2]);
            XWCHAR* img_dst = get_img_buf(ti);
            if (img_dst && MmIsAddressValid(img_dst) && MmIsAddressValid(img_dst + 259)) {
                metro360::LibWcsCopySafe(img_dst, 260, cov_uri);
                t[1069] = 1;
            }
        }
    } else {
        XWCHAR zero = 0;
        memcpy(t + 536, &zero, sizeof(XWCHAR));
        XWCHAR icon_uri[260];
        bool set_thumb = false;
        if (is_app) {
            if (!metro360::FindIconUriByMarker(marker, icon_uri)) {
                metro360::LibWcsCopySafe(icon_uri, 260, reinterpret_cast<const XWCHAR*>(u"common://ico_64x_Apps.png"));
            }
            set_thumb = true;
        } else if (allow_fallback_icon && is_marker) {
            metro360::LibWcsCopySafe(icon_uri, 260, reinterpret_cast<const XWCHAR*>(u"common://ico_64x_controller.png"));
            set_thumb = true;
        }
        if (set_thumb) {
            void** vt = *reinterpret_cast<void***>(t);
            if (vt && MmIsAddressValid(vt) && MmIsAddressValid(vt + 2) && vt[2] && MmIsAddressValid(vt[2])) {
                TitleGetImagePathVFn get_img_buf = reinterpret_cast<TitleGetImagePathVFn>(vt[2]);
                XWCHAR* img_dst = get_img_buf(ti);
                if (img_dst && MmIsAddressValid(img_dst) && MmIsAddressValid(img_dst + 259)) {
                    metro360::LibWcsCopySafe(img_dst, 260, icon_uri);
                    t[1069] = 1;
                }
            }
        }
    }
    return has_cover;
}

static int32_t Hook_AddTitleInfo(void* mgr, void* ti) {
    AddTitleInfoFn orig = reinterpret_cast<AddTitleInfoFn>(Trampoline_AddTitleInfo);
    if (ti && MmIsAddressValid(ti) && MmIsAddressValid(static_cast<uint8_t*>(ti) + 9308 + 127)) {
        uint8_t* t = static_cast<uint8_t*>(ti);
        uint32_t tid = 0, ctype = 0, cat = 0;
        memcpy(&tid, t + 8, 4);
        memcpy(&ctype, t + 1072, 4);
        void* pContent = g_fn_TitleGetData ? g_fn_TitleGetData(ti) : 0;
        const char* marker = (pContent && MmIsAddressValid(pContent) &&
                              MmIsAddressValid(static_cast<uint8_t*>(pContent) + 305))
            ? reinterpret_cast<const char*>(static_cast<uint8_t*>(pContent) + 264)
            : 0;
        const bool is_marker = metro360::LibIsMarker(marker);
        const bool has_cover = ApplyTitleCustomizations(ti, marker, true);
        memcpy(&cat, t + 1076, 4);
        if (has_cover) {
            PluginLog("[lib] cover applied for TID=0x%08X marker='%s'", tid, marker ? marker : "");
        }
        if (is_marker) {
            PluginLog("[lib] AddTitleInfo TID=0x%08X ctype=0x%X cat=0x%X marker='%s' cover=%d",
                      tid, ctype, cat, marker ? marker : "", has_cover ? 1 : 0);
        }
    }
    return orig(mgr, ti);
}

static int32_t Hook_StartMetaTask(void* task, uint8_t* pDone) {
    MetaTaskFn orig_start  = reinterpret_cast<MetaTaskFn>(Trampoline_StartMetaTask);
    MetaTaskFn orig_finish = reinterpret_cast<MetaTaskFn>(Trampoline_FinishMetaTask);

    if (task && MmIsAddressValid(task) && MmIsAddressValid(static_cast<uint8_t*>(task) + 583)) {
        uint8_t* tk = static_cast<uint8_t*>(task);
        const char* marker = reinterpret_cast<const char*>(tk + 288);
        if (metro360::LibIsMarker(marker)) {
            char marker_copy[44];
            metro360::LibStrCopy(marker_copy, sizeof(marker_copy), marker);

            uint8_t* pLoad = 0;
            memcpy(&pLoad, tk + 580, 4);
            void* ti = 0;
            if (pLoad && MmIsAddressValid(pLoad) && MmIsAddressValid(pLoad + 368)) {
                int32_t zero_hr = 0;
                memcpy(pLoad + 12, &zero_hr, 4);
                uint8_t* pContent = 0;
                memcpy(&pContent, pLoad + 360, 4);
                if (pContent && MmIsAddressValid(pContent) && MmIsAddressValid(pContent + 38403)) {
                    memcpy(pContent + 38400, tk + 348, 4);
                } else {
                    pLoad[368] = 0;
                }
                memcpy(&ti, pLoad + 364, 4);
                if (ti && MmIsAddressValid(ti)) {
                    ApplyTitleCustomizations(ti, marker_copy, true);
                }
            }

            int32_t hr = orig_finish(task, pDone);
            if (ti && MmIsAddressValid(ti)) {
                ApplyTitleCustomizations(ti, marker_copy, true);
            }
            PluginLog("[lib] StartMetaTask bypassed STFS for '%s' -> hr=0x%08X", marker_copy, hr);
            return hr;
        }
    }
    return orig_start(task, pDone);
}

static int32_t Hook_FinishMetaTask(void* task, uint8_t* pDone) {
    MetaTaskFn orig = reinterpret_cast<MetaTaskFn>(Trampoline_FinishMetaTask);
    void* ti = 0;
    char marker_copy[44];
    marker_copy[0] = '\0';
    if (task && MmIsAddressValid(task) && MmIsAddressValid(static_cast<uint8_t*>(task) + 583)) {
        uint8_t* tk = static_cast<uint8_t*>(task);
        metro360::LibStrCopy(marker_copy, sizeof(marker_copy), reinterpret_cast<const char*>(tk + 288));
        uint8_t* pLoad = 0;
        memcpy(&pLoad, tk + 580, 4);
        if (pLoad && MmIsAddressValid(pLoad) && MmIsAddressValid(pLoad + 367)) {
            memcpy(&ti, pLoad + 364, 4);
        }
    }
    int32_t hr = orig(task, pDone);
    if (hr >= 0 && pDone && MmIsAddressValid(pDone) && *pDone != 0 && ti && MmIsAddressValid(ti)) {
        ApplyTitleCustomizations(ti, marker_copy, true);
    }
    return hr;
}

static int32_t Hook_TitleLaunch(void* ti, uint32_t dwUserIndex, uint32_t arg3, uint32_t arg4) {
    TitleLaunchFn orig = reinterpret_cast<TitleLaunchFn>(Trampoline_TitleLaunch);
    if (ti && MmIsAddressValid(ti) && g_fn_TitleGetData) {
        void* pContent = g_fn_TitleGetData(ti);
        if (pContent && MmIsAddressValid(pContent) &&
            MmIsAddressValid(static_cast<uint8_t*>(pContent) + 323)) {
            const char* fn = reinterpret_cast<const char*>(static_cast<uint8_t*>(pContent) + 264);
            uint32_t tid = 0;
            memcpy(&tid, static_cast<uint8_t*>(pContent) + 320, 4);
            char launch[240];
            if (metro360::FindCustomEntryByMarkerOrTid(fn, tid, launch)) {
                LaunchCustomTarget(launch, "TitleLaunch");
                return 0;
            }
        }
    }
    return orig(ti, dwUserIndex, arg3, arg4);
}

static uint32_t Hook_LaunchContent(void* pContent, const char* szXex, void* pLaunchData, uint32_t dwLaunchDataSize) {
    LaunchContentFn orig = reinterpret_cast<LaunchContentFn>(Trampoline_LaunchContent);
    if (pContent && MmIsAddressValid(pContent) &&
        MmIsAddressValid(static_cast<uint8_t*>(pContent) + 323)) {
        const char* fn = reinterpret_cast<const char*>(static_cast<uint8_t*>(pContent) + 264);
        uint32_t tid = 0;
        memcpy(&tid, static_cast<uint8_t*>(pContent) + 320, 4);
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

    bool ok_sb = metro360::InstallDetour4(kAddrXamSolidBrush, kExpXamSolidBrush,
        reinterpret_cast<void*>(Hook_XamSolidBrush), reinterpret_cast<void*>(Trampoline_XamSolidBrush), 24);
    PluginLog("xam hook SolidBrush @ 0x%08X: %s", kAddrXamSolidBrush, ok_sb ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_gb = metro360::InstallDetour4(kAddrXamGradBrush, kExpXamGradBrush,
        reinterpret_cast<void*>(Hook_XamGradBrush), reinterpret_cast<void*>(Trampoline_XamGradBrush), 24);
    PluginLog("xam hook GradBrush @ 0x%08X: %s", kAddrXamGradBrush, ok_gb ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_cf = metro360::InstallDetour4(kAddrXamColorFactor, kExpXamColorFactor,
        reinterpret_cast<void*>(Hook_XamColorFactor), reinterpret_cast<void*>(Trampoline_XamColorFactor), 24);
    PluginLog("xam hook ColorFactor @ 0x%08X: %s", kAddrXamColorFactor, ok_cf ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_pl = metro360::InstallDetour4(kAddrXamPngLoader, kExpXamPngLoader,
        reinterpret_cast<void*>(Hook_XamPngLoader), reinterpret_cast<void*>(Trampoline_XamPngLoader), 24);
    PluginLog("xam hook PngLoader @ 0x%08X: %s", kAddrXamPngLoader, ok_pl ? "OK" : "SIGNATURE_MISMATCH");

    return ok_sb || ok_gb || ok_cf || ok_pl;
}

static bool InstallDashHooks() {
    char hex[7];
    metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
    PluginLog("dash.xex signature matched at 0x%08X (accent=#%s), installing hooks...", kAddrXuiLoadFull, hex);

    bool ok_load = metro360::InstallDetour4(kAddrXuiLoadFull, kExpXuiLoadFull,
        reinterpret_cast<void*>(Hook_XuiLoadFull), reinterpret_cast<void*>(Trampoline_XuiLoadFull), 24);
    PluginLog("hook XuiLoadFull @ 0x%08X: %s", kAddrXuiLoadFull, ok_load ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_exec = metro360::InstallDetour4(kAddrExecEpix, kExpExecEpix,
        reinterpret_cast<void*>(Hook_ExecEpix), reinterpret_cast<void*>(Trampoline_ExecEpix), 24);
    PluginLog("hook ExecEpix @ 0x%08X: %s", kAddrExecEpix, ok_exec ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_nav = metro360::VerifyWords(kAddrNavLocalGate, &kExpNavLocalGate, 1) &&
                  metro360::WriteU32(kAddrNavLocalGate, kPatNavLocalGate);
    PluginLog("patch EcNavToLocalEpixManifest gate @ 0x%08X: %s", kAddrNavLocalGate, ok_nav ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_launch = metro360::VerifyWords(kAddrLaunchLocGate, &kExpLaunchLocGate, 1) &&
                     metro360::WriteU32(kAddrLaunchLocGate, kPatLaunchLocGate);
    PluginLog("patch EcLaunchLocalTitle gate @ 0x%08X: %s", kAddrLaunchLocGate, ok_launch ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dsb = metro360::InstallDetour4(kAddrDashSolidBrush, kExpDashSolidBrush,
        reinterpret_cast<void*>(Hook_DashSolidBrush), reinterpret_cast<void*>(Trampoline_DashSolidBrush), 24);
    PluginLog("dash hook SolidBrush @ 0x%08X: %s", kAddrDashSolidBrush, ok_dsb ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dgb = metro360::InstallDetour4(kAddrDashGradBrush, kExpDashGradBrush,
        reinterpret_cast<void*>(Hook_DashGradBrush), reinterpret_cast<void*>(Trampoline_DashGradBrush), 24);
    PluginLog("dash hook GradBrush @ 0x%08X: %s", kAddrDashGradBrush, ok_dgb ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dcf = metro360::InstallDetour4(kAddrDashColorFactor, kExpDashColorFactor,
        reinterpret_cast<void*>(Hook_DashColorFactor), reinterpret_cast<void*>(Trampoline_DashColorFactor), 24);
    PluginLog("dash hook ColorFactor @ 0x%08X: %s", kAddrDashColorFactor, ok_dcf ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dpl1 = metro360::InstallDetour4(kAddrDashPngLoader1, kExpDashPngLoader1,
        reinterpret_cast<void*>(Hook_DashPngLoader1), reinterpret_cast<void*>(Trampoline_DashPngLoader1), 24);
    PluginLog("dash hook PngLoader1 @ 0x%08X: %s", kAddrDashPngLoader1, ok_dpl1 ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_dpl2 = metro360::InstallDetour4(kAddrDashPngLoader2, kExpDashPngLoader2,
        reinterpret_cast<void*>(Hook_DashPngLoader2), reinterpret_cast<void*>(Trampoline_DashPngLoader2), 24);
    PluginLog("dash hook PngLoader2 @ 0x%08X: %s", kAddrDashPngLoader2, ok_dpl2 ? "OK" : "SIGNATURE_MISMATCH");

    const uint32_t addr_ins = ResolveDashFn(kAddrInsertSortedEntry, kExpInsertSortedEntry);
    g_fn_InsertSortedEntry = addr_ins ? reinterpret_cast<InsertSortedEntryFn>(addr_ins) : 0;
    PluginLog("dash helper InsertSortedEntry @ 0x%08X: %s", addr_ins, addr_ins ? "OK" : "SIGNATURE_MISMATCH");

    const uint32_t addr_tgd = ResolveDashFn(kAddrTitleGetData, kExpTitleGetData);
    g_fn_TitleGetData = addr_tgd ? reinterpret_cast<TitleGetDataFn>(addr_tgd) : 0;
    PluginLog("dash helper TitleGetData @ 0x%08X: %s", addr_tgd, addr_tgd ? "OK" : "SIGNATURE_MISMATCH");

    const uint32_t addr_enum = ResolveDashFn(kAddrEnumDeviceContent, kExpEnumDeviceContent);
    bool ok_enum = addr_enum && metro360::InstallDetour4(addr_enum, kExpEnumDeviceContent,
        reinterpret_cast<void*>(Hook_EnumDeviceContent), reinterpret_cast<void*>(Trampoline_EnumDeviceContent), 24);
    PluginLog("dash hook EnumDeviceContent @ 0x%08X: %s", addr_enum, ok_enum ? "OK" : "SIGNATURE_MISMATCH");

    const uint32_t addr_add = ResolveDashFn(kAddrAddTitleInfo, kExpAddTitleInfo);
    bool ok_add = addr_add && metro360::InstallDetour4(addr_add, kExpAddTitleInfo,
        reinterpret_cast<void*>(Hook_AddTitleInfo), reinterpret_cast<void*>(Trampoline_AddTitleInfo), 24);
    PluginLog("dash hook AddTitleInfo @ 0x%08X: %s", addr_add, ok_add ? "OK" : "SIGNATURE_MISMATCH");

    const uint32_t addr_tl = ResolveDashFn(kAddrTitleLaunch, kExpTitleLaunch);
    bool ok_tl = addr_tl && metro360::InstallDetour4(addr_tl, kExpTitleLaunch,
        reinterpret_cast<void*>(Hook_TitleLaunch), reinterpret_cast<void*>(Trampoline_TitleLaunch), 24);
    PluginLog("dash hook TitleLaunch @ 0x%08X: %s", addr_tl, ok_tl ? "OK" : "SIGNATURE_MISMATCH");

    const uint32_t addr_lc = ResolveDashFn(kAddrLaunchContent, kExpLaunchContent);
    bool ok_lc = addr_lc && metro360::InstallDetour4(addr_lc, kExpLaunchContent,
        reinterpret_cast<void*>(Hook_LaunchContent), reinterpret_cast<void*>(Trampoline_LaunchContent), 24);
    PluginLog("dash hook LaunchContent @ 0x%08X: %s", addr_lc, ok_lc ? "OK" : "SIGNATURE_MISMATCH");

    const uint32_t addr_smt = ResolveDashFn(kAddrStartMetaTask, kExpStartMetaTask);
    bool ok_smt = addr_smt && metro360::InstallDetour4(addr_smt, kExpStartMetaTask,
        reinterpret_cast<void*>(Hook_StartMetaTask), reinterpret_cast<void*>(Trampoline_StartMetaTask), 24);
    PluginLog("dash hook StartMetaTask @ 0x%08X: %s", addr_smt, ok_smt ? "OK" : "SIGNATURE_MISMATCH");

    const uint32_t addr_fmt = ResolveDashFn(kAddrFinishMetaTask, kExpFinishMetaTask);
    bool ok_fmt = addr_fmt && metro360::InstallDetour4(addr_fmt, kExpFinishMetaTask,
        reinterpret_cast<void*>(Hook_FinishMetaTask), reinterpret_cast<void*>(Trampoline_FinishMetaTask), 24);
    PluginLog("dash hook FinishMetaTask @ 0x%08X: %s", addr_fmt, ok_fmt ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_lua_title = metro360::VerifyBytes4(kAddrLuaKeepAppTitle, kExpLuaKeepAppTitle) &&
                        metro360::WriteBytes4(kAddrLuaKeepAppTitle, kPatLuaKeepAppTitle);
    PluginLog("patch Lua KeepAppTitle @ 0x%08X: %s", kAddrLuaKeepAppTitle, ok_lua_title ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_lua_boxart = metro360::VerifyBytes4(kAddrLuaBoxartFromImg, kExpLuaBoxartFromImg) &&
                         metro360::WriteBytes4(kAddrLuaBoxartFromImg, kPatLuaBoxartFromImg);
    PluginLog("patch Lua BoxartFromSlotImage @ 0x%08X: %s", kAddrLuaBoxartFromImg, ok_lua_boxart ? "OK" : "SIGNATURE_MISMATCH");

    bool ok_slot = false;
    uint32_t slot_cmp_addr = 0;
    if (metro360::VerifyWords(kAddrSlotImageCmp, kExpSlotImageCmp, 4)) slot_cmp_addr = kAddrSlotImageCmp;
    else if (metro360::VerifyWords(kAddrSlotImageCmp + 0xA00u, kExpSlotImageCmp, 4)) slot_cmp_addr = kAddrSlotImageCmp + 0xA00u;
    else if (metro360::VerifyWords(kAddrSlotImageCmp - 0xA00u, kExpSlotImageCmp, 4)) slot_cmp_addr = kAddrSlotImageCmp - 0xA00u;
    if (slot_cmp_addr != 0) {
        const uint32_t tr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(Trampoline_MatchBoxart));
        const uint32_t fn = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(Hook_MatchSlotOrBoxart));
        uint32_t stub[5];
        stub[0] = 0x7FC3F378u;
        stub[1] = 0x3D600000u | ((fn >> 16) & 0xFFFFu);
        stub[2] = 0x616B0000u | (fn & 0xFFFFu);
        stub[3] = 0x7D6903A6u;
        stub[4] = 0x4E800420u;
        if (metro360::WriteWords(tr, stub, 5)) {
            uint32_t call_stub[4];
            call_stub[0] = 0x3D600000u | ((tr >> 16) & 0xFFFFu);
            call_stub[1] = 0x616B0000u | (tr & 0xFFFFu);
            call_stub[2] = 0x7D6903A6u;
            call_stub[3] = 0x4E800421u;
            ok_slot = metro360::WriteWords(slot_cmp_addr, call_stub, 4);
        }
    }
    PluginLog("hook SlotImage/boxart @ 0x%08X: %s", slot_cmp_addr ? slot_cmp_addr : kAddrSlotImageCmp, ok_slot ? "OK" : "FAIL");

    return ok_load || ok_exec || ok_nav || ok_launch || ok_dsb || ok_dgb || ok_dcf || ok_dpl1 || ok_dpl2 ||
           ok_enum || ok_add || ok_tl || ok_lc || ok_smt || ok_fmt || ok_lua_title || ok_lua_boxart || ok_slot;
}

}  // namespace

extern "C" void plugin_main(HANDLE module) {
    (void)module;

    if (!XboxKrnlVersion || XboxKrnlVersion->build != kTargetBuild) {
        DbgPrint("[metro360] Unsupported kernel build %u (expected %u)\n",
                 XboxKrnlVersion ? XboxKrnlVersion->build : 0, kTargetBuild);
        return;
    }

    if (!InitKernelProcs()) {
        DbgPrint("[metro360] InitKernelProcs failed\n");
        return;
    }

    LinkMount("metro360:", kPluginDeviceDir);
    LinkMount("hdd1:", kHddRootDevice);
    metro360::LoadAccentFromDisk();
    metro360::InitLibraryInject();
    int lib_cnt = metro360::LoadLibraryFromDisk(true);
    char hex[7];
    metro360::FormatHexRgb(metro360::GetAccentRgb(), hex);
    PluginLog("metro360-redux plugin started (xsdk, build=%u, lang=%u, ru=%d, accent=#%s, lib=%d)",
              XboxKrnlVersion->build,
              metro360::GetConsoleLanguageCode(),
              metro360::IsConsoleRussian() ? 1 : 0,
              hex, lib_cnt);

    metro360::StartLayoutSyncServer(&g_running, PluginLog, LinkMount);

    while (g_running) {
        if (!g_xam_hooked && metro360::VerifyWords(kAddrXamSolidBrush, kExpXamSolidBrush, 4)) {
            g_xam_hooked = true;
            InstallXamHooks();
        }
        if (metro360::VerifyWords(kAddrXuiLoadFull, kExpXuiLoadFull, 4)) {
            LinkMount("metro360:", kPluginDeviceDir);
            LinkMount("hdd1:", kHddRootDevice);
            metro360::LoadAccentFromDisk();
            int cnt = metro360::LoadLibraryFromDisk(true);
            PluginLog("[lib] loaded %d items from metro360:\\library.json", cnt);
            InstallDashHooks();
        }
        PluginSleepMs(10);
    }
}
