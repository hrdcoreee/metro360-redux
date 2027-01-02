// MetroLayoutEditor - Native 60 FPS Xbox 360 Metro Dashboard Layout Editor
//
// Controls:
//   D-Pad / LS : Spatial navigate tiles (or modal items)
//   LB / RB    : Switch channel tab
//   A          : Edit selected tile (or add tile on empty slot)
//   X          : Move / Swap mode
//   Y          : Choose XUR8 grid template (visual diagram picker)
//   LT         : Tab manager (Add / Rename / Default / Delete)
//   RT         : Load preset from metro360:\layouts\
//   START      : Save & Apply menu (Apply -> dash.xex, Save Preset + JPEG, Exit)
//   BACK       : Quick exit to dash.xex

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <xsdk/kernel.h>
#include <xsdk/system.h>
#include <xsdk/xam.h>

#include "kernel_mount.h"
#include "layout_model.h"
#include "gfx.h"

#define _snprintf snprintf
#define _stricmp  strcasecmp
#define _strnicmp strncasecmp
#define ZeroMemory(p, n) memset((p), 0, (n))
#define GetTickCount()   EditorTickMs()
#define DeleteFileA(p)   unlink(p)

#define XINPUT_GAMEPAD_DPAD_UP        INPUT_GAMEPAD_DPAD_UP
#define XINPUT_GAMEPAD_DPAD_DOWN      INPUT_GAMEPAD_DPAD_DOWN
#define XINPUT_GAMEPAD_DPAD_LEFT      INPUT_GAMEPAD_DPAD_LEFT
#define XINPUT_GAMEPAD_DPAD_RIGHT     INPUT_GAMEPAD_DPAD_RIGHT
#define XINPUT_GAMEPAD_START          INPUT_GAMEPAD_START
#define XINPUT_GAMEPAD_BACK           INPUT_GAMEPAD_BACK
#define XINPUT_GAMEPAD_LEFT_THUMB     INPUT_GAMEPAD_LEFT_THUMB
#define XINPUT_GAMEPAD_RIGHT_THUMB    INPUT_GAMEPAD_RIGHT_THUMB
#define XINPUT_GAMEPAD_LEFT_SHOULDER  INPUT_GAMEPAD_LEFT_SHOULDER
#define XINPUT_GAMEPAD_RIGHT_SHOULDER INPUT_GAMEPAD_RIGHT_SHOULDER
#define XINPUT_GAMEPAD_A              INPUT_GAMEPAD_A
#define XINPUT_GAMEPAD_B              INPUT_GAMEPAD_B
#define XINPUT_GAMEPAD_X              INPUT_GAMEPAD_X
#define XINPUT_GAMEPAD_Y              INPUT_GAMEPAD_Y

typedef uint32_t DWORD;
typedef uint32_t ULONG;
typedef uint16_t WORD;
typedef uint16_t WCHAR;
typedef const uint16_t* LPCWSTR;

static void ExitToDash();

static size_t EdUtf8ToUtf16(const char* utf8, uint16_t* out, size_t cap) {
    if (!out || cap == 0) return 0;
    if (!utf8) { out[0] = 0; return 0; }
    size_t oi = 0;
    const unsigned char* p = reinterpret_cast<const unsigned char*>(utf8);
    while (*p && oi + 1 < cap) {
        uint32_t cp = '?';
        if (p[0] < 0x80u) { cp = *p++; }
        else if ((p[0] & 0xE0u) == 0xC0u && (p[1] & 0xC0u) == 0x80u) { cp = ((p[0] & 0x1Fu) << 6) | (p[1] & 0x3Fu); p += 2; }
        else if ((p[0] & 0xF0u) == 0xE0u && (p[1] & 0xC0u) == 0x80u && (p[2] & 0xC0u) == 0x80u) {
            cp = ((p[0] & 0x0Fu) << 12) | ((p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu); p += 3;
        } else if ((p[0] & 0xF8u) == 0xF0u && (p[1] & 0xC0u) == 0x80u && (p[2] & 0xC0u) == 0x80u && (p[3] & 0xC0u) == 0x80u) {
            cp = ((p[0] & 0x07u) << 18) | ((p[1] & 0x3Fu) << 12) | ((p[2] & 0x3Fu) << 6) | (p[3] & 0x3Fu); p += 4;
        } else { p++; }
        if (cp <= 0xFFFFu) out[oi++] = static_cast<uint16_t>(cp);
        else if (oi + 2 < cap) {
            cp -= 0x10000u;
            out[oi++] = static_cast<uint16_t>(0xD800u | (cp >> 10));
            out[oi++] = static_cast<uint16_t>(0xDC00u | (cp & 0x3FFu));
        } else break;
    }
    out[oi] = 0;
    return oi;
}

static size_t EdUtf16ToUtf8(const uint16_t* src, size_t max_chars, char* out, size_t cap) {
    if (!out || cap == 0) return 0;
    if (!src) { out[0] = '\0'; return 0; }
    size_t oi = 0;
    for (size_t i = 0; i < max_chars && src[i] != 0; ++i) {
        uint32_t cp = src[i];
        if (cp >= 0xD800u && cp <= 0xDBFFu && (i + 1) < max_chars && src[i + 1] >= 0xDC00u && src[i + 1] <= 0xDFFFu) {
            cp = 0x10000u + (((cp - 0xD800u) << 10) | (src[++i] - 0xDC00u));
        }
        if (cp < 0x80u) { if (oi + 1 >= cap) break; out[oi++] = static_cast<char>(cp); }
        else if (cp < 0x800u) { if (oi + 2 >= cap) break; out[oi++] = static_cast<char>(0xC0u | (cp >> 6)); out[oi++] = static_cast<char>(0x80u | (cp & 0x3Fu)); }
        else if (cp < 0x10000u) { if (oi + 3 >= cap) break; out[oi++] = static_cast<char>(0xE0u | (cp >> 12)); out[oi++] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)); out[oi++] = static_cast<char>(0x80u | (cp & 0x3Fu)); }
        else { if (oi + 4 >= cap) break; out[oi++] = static_cast<char>(0xF0u | (cp >> 18)); out[oi++] = static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)); out[oi++] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)); out[oi++] = static_cast<char>(0x80u | (cp & 0x3Fu)); }
    }
    out[oi] = '\0';
    return oi;
}

namespace {

enum Mode {
    MODE_CANVAS = 0,
    MODE_INSPECTOR,
    MODE_ACTIONS,
    MODE_ICONS,
    MODE_XEX,
    MODE_TEMPLATES,
    MODE_TABS,
    MODE_PRESETS,
    MODE_SAVE_MENU,
    MODE_ACCENT,
    MODE_LIBRARY,
    MODE_LIB_ADD_XEX,
    MODE_LIB_BROWSE,
    MODE_LIB_EDIT,
};

enum KbdTarget {
    KBD_NONE = 0,
    KBD_TILE_LABEL,
    KBD_TAB_NAME,
    KBD_PRESET_NAME,
    KBD_LIB_TITLE,
    KBD_LIB_TID,
};

struct InputState {
    WORD pressed;
    bool held_up, held_down, held_left, held_right;
    bool lt_pressed, rt_pressed;
    DWORD active_user;
};

static GfxContext    g_gfx;
static DashManifest  g_model;
static int           g_ch_idx       = 0;
static int           g_slot_idx     = 0;
static int           g_swap_src     = -1;
static Mode          g_mode         = MODE_CANVAS;
static int           g_modal_sel    = 0;
static float         g_focus_anim[9];
static ULONG         g_accent_rgb   = 0x107C10u;
static ULONG         g_accent_backup = 0x107C10u;

static PresetInfo    g_presets[kMaxPresets];
static int           g_preset_count = 0;
static XexEntry      g_xex_list[kMaxXexEntries];
static int           g_xex_count    = 0;
static LibraryEntry  g_lib[kMaxLibraryItems];
static int           g_lib_count    = 0;
static bool          g_lib_apps_tab = false;
static int           g_lib_kbd_idx  = -1;
static bool          g_launched_for_library = false;
static BrowseEntry   g_browse[kMaxBrowseEntries];
static int           g_browse_count = 0;
static char          g_browse_dir[220] = "";
static int           g_lib_edit_idx = -1;
static int           g_browse_edit_idx = -1;
static bool          g_icons_for_lib = false;

static char          g_toast[128]   = "";
static DWORD         g_toast_until  = 0;

// XamShowKeyboardUI async state
static bool          g_kbd_active   = false;
static KbdTarget     g_kbd_target   = KBD_NONE;
static XAM_OVERLAPPED g_kbd_ov;
static uint16_t      g_kbd_buf[128];

static bool          g_prev_lt      = false;
static bool          g_prev_rt      = false;
static WORD          g_prev_btns    = 0;
static DWORD         g_dir_repeat_at = 0;
static WORD          g_last_dir      = 0;

static void ShowToast(const char* msg, DWORD ms) {
    _snprintf(g_toast, sizeof(g_toast) - 1, "%s", msg ? msg : "");
    g_toast[sizeof(g_toast) - 1] = '\0';
    g_toast_until = GetTickCount() + ms;
}

static DashChannel* CurCh() {
    if (g_model.channel_count <= 0) return NULL;
    if (g_ch_idx < 0) g_ch_idx = 0;
    if (g_ch_idx >= g_model.channel_count) g_ch_idx = g_model.channel_count - 1;
    return &g_model.channels[g_ch_idx];
}

static void StartKeyboard(KbdTarget target, DWORD user_idx, const char* initial_utf8, LPCWSTR title, LPCWSTR desc) {
    xsdk_xam_prepare(&g_kbd_ov);
    ZeroMemory(g_kbd_buf, sizeof(g_kbd_buf));
    uint16_t defw[128];
    ZeroMemory(defw, sizeof(defw));
    if (initial_utf8 && initial_utf8[0]) {
        EdUtf8ToUtf16(initial_utf8, defw, 128);
    }
    uint32_t r = xsdk_xam_returned(&g_kbd_ov, xsdk_xam_keyboard(user_idx, title, desc, defw, g_kbd_buf, 64, &g_kbd_ov));
    if (r == ERROR_IO_PENDING) {
        g_kbd_active = true;
        g_kbd_target = target;
    } else {
        EditorLog("XamShowKeyboardUI returned %u", r);
        ShowToast(LocStr("\xD0\x9A\xD0\xBB\xD0\xB0\xD0\xB2\xD0\xB8\xD0\xB0\xD1\x82\xD1\x83\xD1\x80\xD0\xB0 \xD0\xBD\xD0\xB5\xD0\xB4\xD0\xBE\xD1\x81\xD1\x82\xD1\x83\xD0\xBF\xD0\xBD\xD0\xB0", "Keyboard unavailable"), 2000);
    }
}

static void PollKeyboard() {
    if (!g_kbd_active) return;
    uint32_t res = xsdk_xam_wait(&g_kbd_ov, 0, NULL);
    if (res == ERROR_IO_INCOMPLETE) return;
    g_kbd_active = false;
    if (res == ERROR_SUCCESS && g_kbd_buf[0] != 0) {
        char utf8[128];
        ZeroMemory(utf8, sizeof(utf8));
        EdUtf16ToUtf8(g_kbd_buf, 128, utf8, sizeof(utf8));
        DashChannel* ch = CurCh();
        if (g_kbd_target == KBD_TILE_LABEL && ch && g_slot_idx < ch->slot_count) {
            _snprintf(ch->slots[g_slot_idx].description, sizeof(ch->slots[g_slot_idx].description) - 1, "%s", utf8);
            ShowToast(LocStr("\xD0\x9F\xD0\xBE\xD0\xB4\xD0\xBF\xD0\xB8\xD1\x81\xD1\x8C \xD0\xBE\xD0\xB1\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xB0", "Label updated"), 1600);
        } else if (g_kbd_target == KBD_TAB_NAME && ch) {
            _snprintf(ch->description, sizeof(ch->description) - 1, "%s", utf8);
            ShowToast(LocStr("\xD0\x92\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0 \xD0\xBF\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB8\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xB0", "Tab renamed"), 1600);
        } else if (g_kbd_target == KBD_LIB_TITLE && g_lib_kbd_idx >= 0 && g_lib_kbd_idx < g_lib_count) {
            _snprintf(g_lib[g_lib_kbd_idx].title, sizeof(g_lib[g_lib_kbd_idx].title) - 1, "%s", utf8);
            SaveLibraryJson(g_lib, g_lib_count);
            ShowToast(LocStr("\xD0\x9D\xD0\xB0\xD0\xB7\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xB8\xD0\xB5 \xD0\xBE\xD0\xB1\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBE", "Title updated"), 1600);
            g_lib_kbd_idx = -1;
        } else if (g_kbd_target == KBD_LIB_TID && g_lib_kbd_idx >= 0 && g_lib_kbd_idx < g_lib_count) {
            char hex_tid[10];
            size_t hl = 0;
            for (const char* p = utf8; *p && hl < 8; ++p) {
                char c = *p;
                if (c >= 'a' && c <= 'f') c = static_cast<char>(c - 'a' + 'A');
                if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F')) {
                    hex_tid[hl++] = c;
                }
            }
            hex_tid[hl] = '\0';
            if (hl == 8) {
                LibraryEntry& it = g_lib[g_lib_kbd_idx];
                _snprintf(it.title_id, sizeof(it.title_id) - 1, "%s", hex_tid);
                it.title_id[sizeof(it.title_id) - 1] = '\0';
                char out_p[140];
                _snprintf(out_p, sizeof(out_p) - 1, "metro360:\\covers\\%s.jpg", it.id);
                out_p[sizeof(out_p) - 1] = '\0';
                if (DownloadXboxCoverHttp(it.title_id, out_p)) {
                    _snprintf(it.cover, sizeof(it.cover) - 1, "%s.jpg", it.id);
                    it.cover[sizeof(it.cover) - 1] = '\0';
                    g_gfx.InvalidateCoverCache();
                    ShowToast(LocStr("TitleID + \xD0\xBE\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD0\xB0 \xD1\x81\xD0\xBA\xD0\xB0\xD1\x87\xD0\xB0\xD0\xBD\xD0\xB0!", "TitleID + cover downloaded!"), 2400);
                } else {
                    ShowToast(LocStr("TitleID \xD1\x81\xD0\xBE\xD1\x85\xD1\x80\xD0\xB0\xD0\xBD\xD1\x91\xD0\xBD (\xD0\xBE\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD0\xB0 \xD0\xBD\xD0\xB5 \xD0\xBD\xD0\xB0\xD0\xB9\xD0\xB4\xD0\xB5\xD0\xBD\xD0\xB0)", "TitleID saved (cover not found)"), 2400);
                }
                SaveLibraryJson(g_lib, g_lib_count);
            } else {
                ShowToast(LocStr("\xD0\x9D\xD1\x83\xD0\xB6\xD0\xBD\xD0\xBE 8 hex-\xD1\x81\xD0\xB8\xD0\xBC\xD0\xB2\xD0\xBE\xD0\xBB\xD0\xBE\xD0\xB2", "Need 8 hex chars"), 2000);
            }
            g_lib_kbd_idx = -1;
        } else if (g_kbd_target == KBD_PRESET_NAME) {
            char safe_id[48];
            SanitizeId(utf8, safe_id, sizeof(safe_id));
            if (SavePresetWithPreview(safe_id, utf8, &g_model, true)) {
                ShowToast(LocStr("\xD0\x9F\xD1\x80\xD0\xB5\xD1\x81\xD0\xB5\xD1\x82 + \xD0\xBF\xD1\x80\xD0\xB5\xD0\xB2\xD1\x8C\xD1\x8E \xD1\x81\xD0\xBE\xD1\x85\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB5\xD0\xBD\xD1\x8B!", "Preset + preview saved!"), 2600);
                EditorLog("Saved preset '%s' (%s.xml) with JPEG preview", utf8, safe_id);
            } else {
                ShowToast(LocStr("\xD0\x9E\xD1\x88\xD0\xB8\xD0\xB1\xD0\xBA\xD0\xB0 \xD1\x81\xD0\xBE\xD1\x85\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F!", "Save failed!"), 2600);
            }
        }
    }
    g_kbd_target = KBD_NONE;
}

static InputState ReadInput() {
    InputState in;
    ZeroMemory(&in, sizeof(in));
    INPUT_STATE st;
    WORD btns = 0;
    bool found = false;
    bool lt = false, rt = false;
    for (DWORD u = 0; u < 4; ++u) {
        if (XamInputGetState(u, 0, &st) == ERROR_SUCCESS) {
            if (!found) {
                in.active_user = u;
                found = true;
            }
            btns |= st.gamepad.buttons;
            if (st.gamepad.thumb_ly > 16000)  btns |= XINPUT_GAMEPAD_DPAD_UP;
            if (st.gamepad.thumb_ly < -16000) btns |= XINPUT_GAMEPAD_DPAD_DOWN;
            if (st.gamepad.thumb_lx < -16000) btns |= XINPUT_GAMEPAD_DPAD_LEFT;
            if (st.gamepad.thumb_lx > 16000)  btns |= XINPUT_GAMEPAD_DPAD_RIGHT;
            if (st.gamepad.left_trigger > 140)  lt = true;
            if (st.gamepad.right_trigger > 140) rt = true;
        }
    }

    WORD dir_mask = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT;
    WORD cur_dir = btns & dir_mask;
    WORD fresh = static_cast<WORD>(btns & ~g_prev_btns);

    DWORD now = GetTickCount();
    if (cur_dir != 0) {
        if (cur_dir != g_last_dir) {
            g_last_dir = cur_dir;
            g_dir_repeat_at = now + 320;
        } else if (now >= g_dir_repeat_at) {
            fresh |= cur_dir;
            g_dir_repeat_at = now + 110;
        }
    } else {
        g_last_dir = 0;
    }

    in.pressed = fresh;
    in.lt_pressed = lt && !g_prev_lt;
    in.rt_pressed = rt && !g_prev_rt;
    g_prev_btns = btns;
    g_prev_lt = lt;
    g_prev_rt = rt;
    return in;
}

static int SpatialNav(const TemplateDef* tpl, int cur, int dx, int dy) {
    if (!tpl || cur < 0 || cur >= tpl->slot_count) return cur;
    const SlotRect& s0 = tpl->slots[cur];
    float cx0 = s0.x + s0.w * 0.5f;
    float cy0 = s0.y + s0.h * 0.5f;
    int best = cur;
    float best_score = 1e9f;
    for (int i = 0; i < tpl->slot_count; ++i) {
        if (i == cur) continue;
        const SlotRect& s = tpl->slots[i];
        float cx = s.x + s.w * 0.5f;
        float cy = s.y + s.h * 0.5f;
        float rx = cx - cx0;
        float ry = cy - cy0;
        if (dx < 0 && rx >= -10.0f) continue;
        if (dx > 0 && rx <= 10.0f)  continue;
        if (dy < 0 && ry >= -10.0f) continue;
        if (dy > 0 && ry <= 10.0f)  continue;
        float primary = (dx != 0) ? fabsf(rx) : fabsf(ry);
        float ortho   = (dx != 0) ? fabsf(ry) : fabsf(rx);
        float score = primary + ortho * 2.1f;
        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }
    return best;
}

static void ExitToDash() {
    g_gfx.Shutdown();
    exit(0);
}

static void ApplyAndExitToDash() {
    char* buf = static_cast<char*>(malloc(131072));
    if (!buf) return;
    DWORD len = 0;
    if (BuildDashHomeXml(&g_model, buf, 131072, &len) && WriteFileAtomic("metro360:\\dashhome.xml", buf, len)) {
        EditorLog("Applied dashhome.xml (%lu B), returning to dash.xex", static_cast<unsigned long>(len));
    }
    free(buf);
    ExitToDash();
}

static void UpdateLogic(const InputState& in) {
    if (g_kbd_active) return;
    DashChannel* ch = CurCh();
    if (!ch) return;
    const TemplateDef* tpl = FindTemplate(ch->template_uri);

    if (g_mode == MODE_CANVAS) {
        if (in.pressed & XINPUT_GAMEPAD_BACK) {
            ExitToDash();
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_START) {
            g_mode = MODE_SAVE_MENU;
            g_modal_sel = 0;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) {
            g_ch_idx = (g_ch_idx - 1 + g_model.channel_count) % g_model.channel_count;
            g_slot_idx = 0;
            g_swap_src = -1;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) {
            g_ch_idx = (g_ch_idx + 1) % g_model.channel_count;
            g_slot_idx = 0;
            g_swap_src = -1;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_DPAD_LEFT)  g_slot_idx = SpatialNav(tpl, g_slot_idx, -1, 0);
        if (in.pressed & XINPUT_GAMEPAD_DPAD_RIGHT) g_slot_idx = SpatialNav(tpl, g_slot_idx,  1, 0);
        if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)    g_slot_idx = SpatialNav(tpl, g_slot_idx,  0, -1);
        if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN)  g_slot_idx = SpatialNav(tpl, g_slot_idx,  0,  1);

        if (in.pressed & XINPUT_GAMEPAD_X) {
            if (ch->definition_path[0]) {
                ShowToast(LocStr("\xD0\x92\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB5\xD0\xBD\xD0\xBD\xD0\xB0\xD1\x8F \xD0\xB2\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0 Xbox 360", "Built-in Xbox 360 tab"), 1600);
                return;
            }
            if (g_slot_idx < ch->slot_count) {
                if (g_swap_src < 0) {
                    g_swap_src = g_slot_idx;
                    ShowToast(LocStr("\xD0\x92\xD1\x8B\xD0\xB1\xD0\xB5\xD1\x80\xD0\xB8 \xD0\xBC\xD0\xB5\xD1\x81\xD1\x82\xD0\xBE \xD0\xB8 \xD0\xBD\xD0\xB0\xD0\xB6\xD0\xBC\xD0\xB8 A / X", "Pick destination, press A / X"), 2600);
                } else {
                    DashSlot tmp = ch->slots[g_swap_src];
                    ch->slots[g_swap_src] = ch->slots[g_slot_idx];
                    ch->slots[g_slot_idx] = tmp;
                    g_swap_src = -1;
                    ShowToast(LocStr("\xD0\x9F\xD0\xBB\xD0\xB8\xD1\x82\xD0\xBA\xD0\xB8 \xD0\xBF\xD0\xBE\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x8F\xD0\xBB\xD0\xB8\xD1\x81\xD1\x8C", "Tiles swapped"), 1400);
                }
            }
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_Y) {
            if (ch->definition_path[0]) {
                ShowToast(LocStr("\xD0\x92\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB5\xD0\xBD\xD0\xBD\xD0\xB0\xD1\x8F \xD0\xB2\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0 Xbox 360", "Built-in Xbox 360 tab"), 1600);
                return;
            }
            g_mode = MODE_TEMPLATES;
            g_modal_sel = 0;
            int cnt = 0;
            const TemplateDef* ts = GetTemplates(&cnt);
            for (int i = 0; i < cnt; ++i) {
                if (strcmp(ts[i].key, tpl->key) == 0) g_modal_sel = i;
            }
            return;
        }
        if (in.lt_pressed) {
            g_mode = MODE_TABS;
            g_modal_sel = 0;
            return;
        }
        if (in.rt_pressed) {
            g_preset_count = ScanPresets(g_presets, kMaxPresets);
            g_mode = MODE_PRESETS;
            g_modal_sel = 0;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_LEFT_THUMB) {
            g_lib_count = LoadLibraryJson(g_lib, kMaxLibraryItems);
            g_mode = MODE_LIBRARY;
            g_modal_sel = 0;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_RIGHT_THUMB) {
            g_accent_backup = g_accent_rgb;
            g_mode = MODE_ACCENT;
            g_modal_sel = 0;
            int acnt = 0;
            const AccentPreset* ap = GetAccentPresets(&acnt);
            for (int i = 0; i < acnt; ++i) {
                if (ap[i].rgb == g_accent_rgb) g_modal_sel = i;
            }
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_A) {
            if (ch->definition_path[0]) {
                ShowToast(LocStr("\xD0\x92\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB5\xD0\xBD\xD0\xBD\xD0\xB0\xD1\x8F \xD0\xB2\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0 Xbox 360", "Built-in Xbox 360 tab"), 1600);
                return;
            }
            if (g_swap_src >= 0) {
                if (g_slot_idx < ch->slot_count) {
                    DashSlot tmp = ch->slots[g_swap_src];
                    ch->slots[g_swap_src] = ch->slots[g_slot_idx];
                    ch->slots[g_slot_idx] = tmp;
                }
                g_swap_src = -1;
                ShowToast("\xD0\x9F\xD0\xBB\xD0\xB8\xD1\x82\xD0\xBA\xD0\xB8 \xD0\xBF\xD0\xBE\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x8F\xD0\xBB\xD0\xB8\xD1\x81\xD1\x8C", 1400);
            } else if (g_slot_idx < ch->slot_count) {
                g_mode = MODE_INSPECTOR;
                g_modal_sel = 0;
            } else if (ch->slot_count < tpl->slot_count) {
                int acnt = 0;
                const ActionPreset* acts = GetActions(&acnt);
                InitDefaultSlot(&ch->slots[ch->slot_count], &acts[3]);
                g_slot_idx = ch->slot_count++;
                g_mode = MODE_INSPECTOR;
                g_modal_sel = 0;
            }
            return;
        }
        if ((in.pressed & XINPUT_GAMEPAD_B) && g_swap_src >= 0) {
            g_swap_src = -1;
            ShowToast("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xBC\xD0\xB5\xD1\x89\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xB5 \xD0\xBE\xD1\x82\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xB5\xD0\xBD\xD0\xBE", 1200);
        }
        return;
    }

    if (g_mode == MODE_INSPECTOR) {
        const int item_count = 7;
        if (in.pressed & XINPUT_GAMEPAD_B) { g_mode = MODE_CANVAS; return; }
        if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + item_count) % item_count;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % item_count;
        if (in.pressed & XINPUT_GAMEPAD_A) {
            DashSlot* sl = &ch->slots[g_slot_idx];
            if (g_modal_sel == 0) {
                StartKeyboard(KBD_TILE_LABEL, in.active_user, sl->description,
                              reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Название плитки" : u"Tile Label"),
                              reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Введите текст для плитки" : u"Enter display label"));
            } else if (g_modal_sel == 1) {
                g_mode = MODE_ACTIONS; g_modal_sel = 0;
            } else if (g_modal_sel == 2) {
                g_mode = MODE_ICONS; g_modal_sel = 0;
            } else if (g_modal_sel == 3) {
                g_xex_count = ScanHddXexFiles(g_xex_list, kMaxXexEntries);
                g_mode = MODE_XEX; g_modal_sel = 0;
            } else if (g_modal_sel == 4) {
                sl->controller_required = !sl->controller_required;
            } else if (g_modal_sel == 5) {
                sl->enabled = !sl->enabled;
            } else if (g_modal_sel == 6) {
                for (int i = g_slot_idx; i + 1 < ch->slot_count; ++i) ch->slots[i] = ch->slots[i + 1];
                ch->slot_count--;
                if (g_slot_idx >= ch->slot_count && g_slot_idx > 0) g_slot_idx--;
                g_mode = MODE_CANVAS;
                ShowToast("\xD0\x9F\xD0\xBB\xD0\xB8\xD1\x82\xD0\xBA\xD0\xB0 \xD1\x83\xD0\xB4\xD0\xB0\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xB0", 1400);
            }
        }
        return;
    }

    if (g_mode == MODE_ACTIONS) {
        int cnt = 0;
        const ActionPreset* acts = GetActions(&cnt);
        if (in.pressed & XINPUT_GAMEPAD_B) { g_mode = MODE_INSPECTOR; g_modal_sel = 1; return; }
        if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + cnt) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_A) {
            InitDefaultSlot(&ch->slots[g_slot_idx], &acts[g_modal_sel]);
            g_mode = MODE_INSPECTOR; g_modal_sel = 1;
            ShowToast("\xD0\x94\xD0\xB5\xD0\xB9\xD1\x81\xD1\x82\xD0\xB2\xD0\xB8\xD0\xB5 \xD0\xBE\xD0\xB1\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBE", 1400);
        }
        return;
    }

    if (g_mode == MODE_ICONS) {
        int cnt = 0;
        const IconDef* icons = GetIcons(&cnt);
        const int cols = 8;
        if (in.pressed & XINPUT_GAMEPAD_B) {
            if (g_icons_for_lib) {
                g_icons_for_lib = false;
                g_mode = MODE_LIB_EDIT;
                g_modal_sel = 4;
            } else {
                g_mode = MODE_INSPECTOR;
                g_modal_sel = 2;
            }
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_DPAD_LEFT)  g_modal_sel = (g_modal_sel - 1 + cnt) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_RIGHT) g_modal_sel = (g_modal_sel + 1) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)    g_modal_sel = (g_modal_sel - cols + cnt) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN)  g_modal_sel = (g_modal_sel + cols) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_A) {
            if (g_icons_for_lib && g_lib_edit_idx >= 0 && g_lib_edit_idx < g_lib_count) {
                _snprintf(g_lib[g_lib_edit_idx].icon, sizeof(g_lib[g_lib_edit_idx].icon) - 1, "%s", icons[g_modal_sel].path);
                g_lib[g_lib_edit_idx].icon[sizeof(g_lib[g_lib_edit_idx].icon) - 1] = '\0';
                SaveLibraryJson(g_lib, g_lib_count);
                g_icons_for_lib = false;
                g_mode = MODE_LIB_EDIT;
                g_modal_sel = 4;
                ShowToast(LocStr("\xD0\x98\xD0\xBA\xD0\xBE\xD0\xBD\xD0\xBA\xD0\xB0 \xD0\xBE\xD0\xB1\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xB0", "Icon updated"), 1400);
            } else {
                _snprintf(ch->slots[g_slot_idx].icon, sizeof(ch->slots[g_slot_idx].icon) - 1, "%s", icons[g_modal_sel].path);
                ch->slots[g_slot_idx].shallow_img[0] = '\0';
                g_mode = MODE_INSPECTOR; g_modal_sel = 2;
                ShowToast("\xD0\x98\xD0\xBA\xD0\xBE\xD0\xBD\xD0\xBA\xD0\xB0 \xD0\xB2\xD1\x8B\xD0\xB1\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB0", 1200);
            }
        }
        return;
    }

    if (g_mode == MODE_XEX) {
        if (in.pressed & XINPUT_GAMEPAD_B) { g_mode = MODE_INSPECTOR; g_modal_sel = 3; return; }
        if (g_xex_count > 0) {
            if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + g_xex_count) % g_xex_count;
            if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % g_xex_count;
            if (in.pressed & XINPUT_GAMEPAD_A) {
                DashSlot* sl = &ch->slots[g_slot_idx];
                sl->definition_path[0] = '\0';
                _snprintf(sl->cmd, sizeof(sl->cmd) - 1, "EcLaunchLocalTitle");
                _snprintf(sl->param, sizeof(sl->param) - 1, "%s", g_xex_list[g_modal_sel].path);
                _snprintf(sl->description, sizeof(sl->description) - 1, "%s", g_xex_list[g_modal_sel].label);
                _snprintf(sl->name, sizeof(sl->name) - 1, "%s", g_xex_list[g_modal_sel].label);
                _snprintf(sl->icon, sizeof(sl->icon) - 1, "common://ico_64x_Manage.png");
                sl->enabled = true;
                g_mode = MODE_INSPECTOR; g_modal_sel = 0;
                ShowToast("\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xB5 \xD0\xB2\xD1\x8B\xD0\xB1\xD1\x80\xD0\xB0\xD0\xBD\xD0\xBE", 1400);
            }
        }
        return;
    }

    if (g_mode == MODE_TEMPLATES) {
        int cnt = 0;
        const TemplateDef* ts = GetTemplates(&cnt);
        if (in.pressed & XINPUT_GAMEPAD_B) { g_mode = MODE_CANVAS; return; }
        if (in.pressed & XINPUT_GAMEPAD_DPAD_LEFT)  g_modal_sel = (g_modal_sel - 1 + cnt) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_RIGHT) g_modal_sel = (g_modal_sel + 1) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)    g_modal_sel = (g_modal_sel - 3 + cnt) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN)  g_modal_sel = (g_modal_sel + 3) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_A) {
            _snprintf(ch->template_uri, sizeof(ch->template_uri) - 1, "%s", ts[g_modal_sel].uri);
            if (g_slot_idx >= ts[g_modal_sel].slot_count) g_slot_idx = ts[g_modal_sel].slot_count - 1;
            g_mode = MODE_CANVAS;
            ShowToast(ts[g_modal_sel].name, 1600);
        }
        return;
    }

    if (g_mode == MODE_TABS) {
        const int cnt = 4;
        if (in.pressed & XINPUT_GAMEPAD_B) { g_mode = MODE_CANVAS; return; }
        if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + cnt) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_A) {
            if (g_modal_sel == 0 && g_model.channel_count < kMaxChannels) {
                int n = g_model.channel_count++;
                ZeroMemory(&g_model.channels[n], sizeof(g_model.channels[n]));
                _snprintf(g_model.channels[n].id, sizeof(g_model.channels[n].id) - 1, "TAB%d", n + 1);
                _snprintf(g_model.channels[n].description, sizeof(g_model.channels[n].description) - 1, "\xD0\xB2\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0 %d", n + 1);
                _snprintf(g_model.channels[n].template_uri, sizeof(g_model.channels[n].template_uri) - 1, "epix://template6hd.xur");
                g_ch_idx = n; g_slot_idx = 0; g_mode = MODE_CANVAS;
                ShowToast("\xD0\x92\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0 \xD0\xB4\xD0\xBE\xD0\xB1\xD0\xB0\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xB0", 1400);
            } else if (g_modal_sel == 1) {
                StartKeyboard(KBD_TAB_NAME, in.active_user, ch->description,
                              reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Название вкладки" : u"Tab Name"),
                              reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Введите новое имя вкладки" : u"Enter new tab name"));
                g_mode = MODE_CANVAS;
            } else if (g_modal_sel == 2) {
                _snprintf(g_model.default_channel_id, sizeof(g_model.default_channel_id) - 1, "%s", ch->id);
                g_mode = MODE_CANVAS;
                ShowToast("\xD0\xA1\xD1\x82\xD0\xB0\xD1\x80\xD1\x82\xD0\xBE\xD0\xB2\xD0\xB0\xD1\x8F \xD0\xB2\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0 \xD0\xBE\xD0\xB1\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xB0", 1600);
            } else if (g_modal_sel == 3 && g_model.channel_count > 1) {
                for (int i = g_ch_idx; i + 1 < g_model.channel_count; ++i) g_model.channels[i] = g_model.channels[i + 1];
                g_model.channel_count--;
                if (g_ch_idx >= g_model.channel_count) g_ch_idx = g_model.channel_count - 1;
                g_slot_idx = 0; g_mode = MODE_CANVAS;
                ShowToast("\xD0\x92\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0 \xD1\x83\xD0\xB4\xD0\xB0\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xB0", 1400);
            }
        }
        return;
    }

    if (g_mode == MODE_PRESETS) {
        if (in.pressed & XINPUT_GAMEPAD_B) { g_mode = MODE_CANVAS; return; }
        if (g_preset_count > 0) {
            if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + g_preset_count) % g_preset_count;
            if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % g_preset_count;
            if (in.pressed & XINPUT_GAMEPAD_A) {
                char path[160];
                _snprintf(path, sizeof(path) - 1, "metro360:\\layouts\\%s", g_presets[g_modal_sel].file);
                char* xml = NULL;
                if (LoadFileToBuffer(path, &xml, NULL)) {
                    ParseDashHomeXml(xml, &g_model);
                    free(xml);
                    g_ch_idx = 0; g_slot_idx = 0; g_mode = MODE_CANVAS;
                    ShowToast("\xD0\x9F\xD1\x80\xD0\xB5\xD1\x81\xD0\xB5\xD1\x82 \xD0\xB7\xD0\xB0\xD0\xB3\xD1\x80\xD1\x83\xD0\xB6\xD0\xB5\xD0\xBD", 1600);
                }
            }
        }
        return;
    }

    if (g_mode == MODE_SAVE_MENU) {
        const int cnt = 5;
        if (in.pressed & XINPUT_GAMEPAD_B) { g_mode = MODE_CANVAS; return; }
        if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + cnt) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_A) {
            if (g_modal_sel == 0) {
                SaveAccentColor(g_accent_rgb);
                ApplyAndExitToDash();
            } else if (g_modal_sel == 1) {
                g_lib_count = LoadLibraryJson(g_lib, kMaxLibraryItems);
                g_mode = MODE_LIBRARY;
                g_modal_sel = 0;
            } else if (g_modal_sel == 2) {
                g_accent_backup = g_accent_rgb;
                g_mode = MODE_ACCENT;
                g_modal_sel = 0;
                int acnt = 0;
                const AccentPreset* ap = GetAccentPresets(&acnt);
                for (int i = 0; i < acnt; ++i) {
                    if (ap[i].rgb == g_accent_rgb) g_modal_sel = i;
                }
            } else if (g_modal_sel == 3) {
                StartKeyboard(KBD_PRESET_NAME, in.active_user, "my_layout",
                              reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Имя пресета" : u"Preset Name"),
                              reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Сохранить в Настройки -> Макет дашборда" : u"Save to Settings -> Dashboard Layout"));
                g_mode = MODE_CANVAS;
            } else if (g_modal_sel == 4) {
                ExitToDash();
            }
        }
        return;
    }

    if (g_mode == MODE_LIBRARY) {
        const char* want = g_lib_apps_tab ? "app" : "game";
        int fidx[kMaxLibraryItems];
        int fcnt = 0;
        for (int i = 0; i < g_lib_count; ++i) {
            if (_stricmp(g_lib[i].kind, want) == 0) fidx[fcnt++] = i;
        }
        if (g_modal_sel >= fcnt) g_modal_sel = (fcnt > 0) ? (fcnt - 1) : 0;

        if (in.pressed & XINPUT_GAMEPAD_B) {
            SaveLibraryJson(g_lib, g_lib_count);
            if (g_launched_for_library) {
                ExitToDash();
                return;
            }
            g_mode = MODE_CANVAS;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_START) {
            g_browse_edit_idx = -1;
            g_browse_dir[0] = '\0';
            g_browse_count = ListDirForXex(g_browse_dir, g_browse, kMaxBrowseEntries);
            g_mode = MODE_LIB_BROWSE;
            g_modal_sel = 0;
            return;
        }
        if (in.pressed & (XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER)) {
            g_lib_apps_tab = !g_lib_apps_tab;
            g_modal_sel = 0;
            return;
        }
        if (fcnt > 0) {
            if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + fcnt) % fcnt;
            if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % fcnt;
        }
        if (in.pressed & XINPUT_GAMEPAD_X) {
            int before = g_lib_count;
            g_lib_count = ScanConsoleMedia(g_lib, g_lib_count, kMaxLibraryItems);
            SaveLibraryJson(g_lib, g_lib_count);
            char msg[80];
            _snprintf(msg, sizeof(msg) - 1, LocStr("\xD0\x9D\xD0\xB0\xD0\xB9\xD0\xB4\xD0\xB5\xD0\xBD\xD0\xBE \xD0\xBD\xD0\xBE\xD0\xB2\xD1\x8B\xD1\x85: %d", "Added new: %d"), g_lib_count - before);
            msg[sizeof(msg) - 1] = '\0';
            ShowToast(msg, 2200);
            return;
        }
        if (fcnt > 0 && (in.pressed & XINPUT_GAMEPAD_A)) {
            g_lib_edit_idx = fidx[g_modal_sel];
            g_mode = MODE_LIB_EDIT;
            g_modal_sel = 0;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_Y) {
            int dl = 0;
            for (int k = 0; k < fcnt; ++k) {
                LibraryEntry& it = g_lib[fidx[k]];
                if (it.cover[0] == '\0' && strlen(it.title_id) == 8) {
                    char out_p[140];
                    _snprintf(out_p, sizeof(out_p) - 1, "metro360:\\covers\\%s.jpg", it.id);
                    out_p[sizeof(out_p) - 1] = '\0';
                    if (DownloadXboxCoverHttp(it.title_id, out_p)) {
                        _snprintf(it.cover, sizeof(it.cover) - 1, "%s.jpg", it.id);
                        it.cover[sizeof(it.cover) - 1] = '\0';
                        dl++;
                    }
                }
            }
            if (dl > 0) {
                g_gfx.InvalidateCoverCache();
                SaveLibraryJson(g_lib, g_lib_count);
            }
            char msg[80];
            _snprintf(msg, sizeof(msg) - 1, LocStr("\xD0\xA1\xD0\xBA\xD0\xB0\xD1\x87\xD0\xB0\xD0\xBD\xD0\xBE \xD0\xBE\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBA: %d", "Downloaded covers: %d"), dl);
            msg[sizeof(msg) - 1] = '\0';
            ShowToast(msg, 2200);
            return;
        }
        if (in.lt_pressed) {
            SaveLibraryJson(g_lib, g_lib_count);
            ExitToDash();
            return;
        }
        if (fcnt > 0 && in.rt_pressed) {
            int rem_idx = fidx[g_modal_sel];
            for (int i = rem_idx; i + 1 < g_lib_count; ++i) g_lib[i] = g_lib[i + 1];
            g_lib_count--;
            g_gfx.InvalidateCoverCache();
            SaveLibraryJson(g_lib, g_lib_count);
            ShowToast(LocStr("\xD0\xA3\xD0\xB4\xD0\xB0\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBE", "Deleted"), 1200);
            return;
        }
        return;
    }

    if (g_mode == MODE_LIB_EDIT) {
        if (g_lib_edit_idx < 0 || g_lib_edit_idx >= g_lib_count) {
            g_mode = MODE_LIBRARY;
            g_modal_sel = 0;
            return;
        }
        const int cnt = 9;
        if (in.pressed & XINPUT_GAMEPAD_B) {
            g_mode = MODE_LIBRARY;
            g_modal_sel = 0;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + cnt) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % cnt;
        if (in.pressed & XINPUT_GAMEPAD_A) {
            LibraryEntry& it = g_lib[g_lib_edit_idx];
            if (g_modal_sel == 0) {
                g_lib_kbd_idx = g_lib_edit_idx;
                StartKeyboard(KBD_LIB_TITLE, in.active_user, it.title,
                              reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Название" : u"Title"),
                              reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Имя на плитке в дашборде" : u"Display name on dashboard tile"));
            } else if (g_modal_sel == 1) {
                g_lib_kbd_idx = g_lib_edit_idx;
                StartKeyboard(KBD_LIB_TID, in.active_user, it.title_id,
                              reinterpret_cast<LPCWSTR>(u"TitleID (8 hex)"),
                              reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Например: 4D5307F1 (скачает обложку)" : u"Example: 4D5307F1 (downloads cover)"));
            } else if (g_modal_sel == 2) {
                g_browse_edit_idx = g_lib_edit_idx;
                g_browse_dir[0] = '\0';
                g_browse_count = ListDirForXex(g_browse_dir, g_browse, kMaxBrowseEntries);
                g_mode = MODE_LIB_BROWSE;
                g_modal_sel = 0;
            } else if (g_modal_sel == 3) {
                if (strlen(it.title_id) == 8) {
                    char out_p[140];
                    _snprintf(out_p, sizeof(out_p) - 1, "metro360:\\covers\\%s.jpg", it.id);
                    out_p[sizeof(out_p) - 1] = '\0';
                    if (DownloadXboxCoverHttp(it.title_id, out_p)) {
                        _snprintf(it.cover, sizeof(it.cover) - 1, "%s.jpg", it.id);
                        it.cover[sizeof(it.cover) - 1] = '\0';
                        g_gfx.InvalidateCoverCache();
                        SaveLibraryJson(g_lib, g_lib_count);
                        ShowToast(LocStr("\xD0\x9E\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD0\xB0 \xD1\x81\xD0\xBA\xD0\xB0\xD1\x87\xD0\xB0\xD0\xBD\xD0\xB0!", "Cover downloaded!"), 2200);
                    } else {
                        ShowToast(LocStr("\xD0\x9E\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD0\xB0 \xD0\xBD\xD0\xB5 \xD0\xBD\xD0\xB0\xD0\xB9\xD0\xB4\xD0\xB5\xD0\xBD\xD0\xB0", "Cover not found"), 2000);
                    }
                } else {
                    g_lib_kbd_idx = g_lib_edit_idx;
                    StartKeyboard(KBD_LIB_TID, in.active_user, "",
                                  reinterpret_cast<LPCWSTR>(u"TitleID (8 hex)"),
                                  reinterpret_cast<LPCWSTR>(IsConsoleRussian() ? u"Введите TitleID для загрузки обложки" : u"Enter TitleID to download cover"));
                }
            } else if (g_modal_sel == 4) {
                g_icons_for_lib = true;
                g_mode = MODE_ICONS;
                g_modal_sel = 0;
            } else if (g_modal_sel == 5) {
                it.cover[0] = '\0';
                g_gfx.InvalidateCoverCache();
                SaveLibraryJson(g_lib, g_lib_count);
                ShowToast(LocStr("\xD0\x9E\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD0\xB0 \xD1\x83\xD0\xB1\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB0", "Cover cleared"), 1400);
            } else if (g_modal_sel == 6) {
                bool now_app = (_stricmp(it.kind, "app") != 0);
                _snprintf(it.kind, sizeof(it.kind) - 1, "%s", now_app ? "app" : "game");
                it.kind[sizeof(it.kind) - 1] = '\0';
                SaveLibraryJson(g_lib, g_lib_count);
                ShowToast(now_app ? LocStr("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xBD\xD0\xB5\xD1\x81\xD0\xB5\xD0\xBD\xD0\xBE \xD0\xB2 \xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Moved to Apps")
                                  : LocStr("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xBD\xD0\xB5\xD1\x81\xD0\xB5\xD0\xBD\xD0\xBE \xD0\xB2 \xD0\x98\xD0\xB3\xD1\x80\xD1\x8B", "Moved to Games"), 1600);
            } else if (g_modal_sel == 7) {
                if (ch->definition_path[0]) {
                    ShowToast(LocStr("\xD0\x9D\xD0\xB5\xD0\xBB\xD1\x8C\xD0\xB7\xD1\x8F \xD0\xB7\xD0\xB0\xD0\xBA\xD1\x80\xD0\xB5\xD0\xBF\xD0\xB8\xD1\x82\xD1\x8C \xD0\xBD\xD0\xB0 social", "Cannot pin on social tab"), 1800);
                } else {
                    const TemplateDef* tpl_cur = FindTemplate(ch->template_uri);
                    if (ch->slot_count < tpl_cur->slot_count) {
                        DashSlot& sl = ch->slots[ch->slot_count++];
                        ZeroMemory(&sl, sizeof(sl));
                        _snprintf(sl.name, sizeof(sl.name) - 1, "%s", it.id);
                        _snprintf(sl.description, sizeof(sl.description) - 1, "%s", it.title);
                        _snprintf(sl.cmd, sizeof(sl.cmd) - 1, "EcLaunchLocalTitle");
                        _snprintf(sl.param, sizeof(sl.param) - 1, "%s", it.launch);
                        if (it.cover[0]) _snprintf(sl.shallow_img, sizeof(sl.shallow_img) - 1, "epix://metro360_covers/%s", it.cover);
                        else _snprintf(sl.icon, sizeof(sl.icon) - 1, "%s", it.icon);
                        sl.enabled = true;
                        ShowToast(LocStr("\xD0\x97\xD0\xB0\xD0\xBA\xD1\x80\xD0\xB5\xD0\xBF\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBE \xD0\xB2 \xD0\xB4\xD0\xB0\xD1\x88!", "Pinned to tab!"), 1800);
                    } else {
                        ShowToast(LocStr("\xD0\x9D\xD0\xB5\xD1\x82 \xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xBD\xD1\x8B\xD1\x85 \xD1\x81\xD0\xBB\xD0\xBE\xD1\x82\xD0\xBE\xD0\xB2", "Tab is full"), 1800);
                    }
                }
            } else if (g_modal_sel == 8) {
                for (int i = g_lib_edit_idx; i + 1 < g_lib_count; ++i) g_lib[i] = g_lib[i + 1];
                g_lib_count--;
                g_gfx.InvalidateCoverCache();
                SaveLibraryJson(g_lib, g_lib_count);
                g_lib_edit_idx = -1;
                g_mode = MODE_LIBRARY;
                g_modal_sel = 0;
                ShowToast(LocStr("\xD0\xA3\xD0\xB4\xD0\xB0\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBE", "Deleted"), 1200);
            }
        }
        return;
    }

    if (g_mode == MODE_LIB_ADD_XEX) {
        if (in.pressed & XINPUT_GAMEPAD_B) {
            g_mode = MODE_LIBRARY;
            g_modal_sel = 0;
            return;
        }
        if (g_xex_count > 0) {
            if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + g_xex_count) % g_xex_count;
            if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % g_xex_count;
            if (in.pressed & XINPUT_GAMEPAD_A) {
                if (g_lib_count < kMaxLibraryItems) {
                    LibraryEntry& e = g_lib[g_lib_count];
                    ZeroMemory(&e, sizeof(e));
                    _snprintf(e.kind, sizeof(e.kind) - 1, "%s", g_lib_apps_tab ? "app" : "game");
                    InferTitleFromXexPath(g_xex_list[g_modal_sel].path, e.title, sizeof(e.title));
                    _snprintf(e.launch, sizeof(e.launch) - 1, "%s", g_xex_list[g_modal_sel].path);
                    _snprintf(e.icon, sizeof(e.icon) - 1, "%s", g_lib_apps_tab ? "common://ico_64x_Apps.png" : "common://ico_64x_controller.png");
                    ReadXexTitleIdEd(e.launch, e.title_id);
                    SanitizeId(e.title, e.id, sizeof(e.id));
                    bool got_cov = false;
                    if (strlen(e.title_id) == 8) {
                        char out_p[140];
                        _snprintf(out_p, sizeof(out_p) - 1, "metro360:\\covers\\%s.jpg", e.id);
                        out_p[sizeof(out_p) - 1] = '\0';
                        if (DownloadXboxCoverHttp(e.title_id, out_p)) {
                            _snprintf(e.cover, sizeof(e.cover) - 1, "%s.jpg", e.id);
                            e.cover[sizeof(e.cover) - 1] = '\0';
                            got_cov = true;
                        }
                    }
                    g_lib_count++;
                    SaveLibraryJson(g_lib, g_lib_count);
                    g_mode = MODE_LIBRARY;
                    // Select newly added item within the active kind filter
                    int fcnt = 0;
                    const char* want = g_lib_apps_tab ? "app" : "game";
                    for (int i = 0; i < g_lib_count; ++i) if (_stricmp(g_lib[i].kind, want) == 0) fcnt++;
                    g_modal_sel = (fcnt > 0) ? (fcnt - 1) : 0;
                    ShowToast(got_cov ? LocStr("\xD0\x94\xD0\xBE\xD0\xB1\xD0\xB0\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBE + \xD0\xBE\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD0\xB0!", "Added + cover!") : LocStr("\xD0\x94\xD0\xBE\xD0\xB1\xD0\xB0\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBE!", "Added!"), 2000);
                }
            }
        }
        return;
    }

    if (g_mode == MODE_LIB_BROWSE) {
        if (in.pressed & XINPUT_GAMEPAD_X) {
            g_xex_count = ScanHddXexFiles(g_xex_list, kMaxXexEntries);
            g_mode = MODE_LIB_ADD_XEX;
            g_modal_sel = 0;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_B) {
            if (g_browse_dir[0] == '\0') {
                if (g_browse_edit_idx >= 0) {
                    g_browse_edit_idx = -1;
                    g_mode = MODE_LIB_EDIT;
                    g_modal_sel = 2;
                } else {
                    g_mode = MODE_LIBRARY;
                    g_modal_sel = 0;
                }
            } else {
                char* slash = strrchr(g_browse_dir, '\\');
                if (slash) *slash = '\0';
                else g_browse_dir[0] = '\0';
                g_browse_count = ListDirForXex(g_browse_dir, g_browse, kMaxBrowseEntries);
                g_modal_sel = 0;
            }
            return;
        }
        if (g_browse_count > 0) {
            if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)   g_modal_sel = (g_modal_sel - 1 + g_browse_count) % g_browse_count;
            if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_modal_sel = (g_modal_sel + 1) % g_browse_count;
            if (in.pressed & XINPUT_GAMEPAD_A) {
                const BrowseEntry& be = g_browse[g_modal_sel];
                if (be.is_dir) {
                    _snprintf(g_browse_dir, sizeof(g_browse_dir) - 1, "%s", be.full_path);
                    g_browse_dir[sizeof(g_browse_dir) - 1] = '\0';
                    g_browse_count = ListDirForXex(g_browse_dir, g_browse, kMaxBrowseEntries);
                    g_modal_sel = 0;
                } else if (g_browse_edit_idx >= 0 && g_browse_edit_idx < g_lib_count) {
                    LibraryEntry& e = g_lib[g_browse_edit_idx];
                    _snprintf(e.launch, sizeof(e.launch) - 1, "%s", be.full_path);
                    e.launch[sizeof(e.launch) - 1] = '\0';
                    if (e.title_id[0] == '\0') {
                        ReadXexTitleIdEd(be.full_path, e.title_id);
                    }
                    SaveLibraryJson(g_lib, g_lib_count);
                    g_browse_edit_idx = -1;
                    g_mode = MODE_LIB_EDIT;
                    g_modal_sel = 2;
                    ShowToast(LocStr("\xD0\x9F\xD1\x83\xD1\x82\xD1\x8C \xD0\xBE\xD0\xB1\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xBB\xD1\x91\xD0\xBD", "Path updated"), 1600);
                } else if (g_lib_count < kMaxLibraryItems) {
                    LibraryEntry& e = g_lib[g_lib_count];
                    ZeroMemory(&e, sizeof(e));
                    _snprintf(e.kind, sizeof(e.kind) - 1, "%s", g_lib_apps_tab ? "app" : "game");
                    InferTitleFromXexPath(be.full_path, e.title, sizeof(e.title));
                    _snprintf(e.launch, sizeof(e.launch) - 1, "%s", be.full_path);
                    _snprintf(e.icon, sizeof(e.icon) - 1, "%s", g_lib_apps_tab ? "common://ico_64x_Apps.png" : "common://ico_64x_controller.png");
                    ReadXexTitleIdEd(be.full_path, e.title_id);
                    char base_id[40];
                    SanitizeId(e.title, base_id, sizeof(base_id));
                    _snprintf(e.id, sizeof(e.id) - 1, "%s", base_id);
                    e.id[sizeof(e.id) - 1] = '\0';
                    int suffix = 2;
                    for (;;) {
                        bool dup = false;
                        for (int i = 0; i < g_lib_count; ++i) {
                            if (_stricmp(g_lib[i].id, e.id) == 0) { dup = true; break; }
                        }
                        if (!dup) break;
                        _snprintf(e.id, sizeof(e.id) - 1, "%s_%d", base_id, suffix++);
                        e.id[sizeof(e.id) - 1] = '\0';
                    }
                    bool got_cov = false;
                    if (strlen(e.title_id) == 8) {
                        char out_p[140];
                        _snprintf(out_p, sizeof(out_p) - 1, "metro360:\\covers\\%s.jpg", e.id);
                        out_p[sizeof(out_p) - 1] = '\0';
                        if (DownloadXboxCoverHttp(e.title_id, out_p)) {
                            _snprintf(e.cover, sizeof(e.cover) - 1, "%s.jpg", e.id);
                            e.cover[sizeof(e.cover) - 1] = '\0';
                            g_gfx.InvalidateCoverCache();
                            got_cov = true;
                        }
                    }
                    g_lib_count++;
                    SaveLibraryJson(g_lib, g_lib_count);
                    g_mode = MODE_LIBRARY;
                    int fcnt = 0;
                    const char* want = g_lib_apps_tab ? "app" : "game";
                    for (int i = 0; i < g_lib_count; ++i) if (_stricmp(g_lib[i].kind, want) == 0) fcnt++;
                    g_modal_sel = (fcnt > 0) ? (fcnt - 1) : 0;
                    ShowToast(got_cov ? LocStr("\xD0\x94\xD0\xBE\xD0\xB1\xD0\xB0\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBE + \xD0\xBE\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD0\xB0!", "Added + cover!") : LocStr("\xD0\x94\xD0\xBE\xD0\xB1\xD0\xB0\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xBE!", "Added!"), 2000);
                }
            }
        }
        return;
    }

    if (g_mode == MODE_ACCENT) {
        int scnt = 0;
        const AccentPreset* swatches = GetAccentPresets(&scnt);
        if (in.pressed & XINPUT_GAMEPAD_B) {
            g_accent_rgb = g_accent_backup;
            g_mode = MODE_CANVAS;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_A) {
            if (SaveAccentColor(g_accent_rgb)) {
                char hx[7];
                FormatAccentHex(g_accent_rgb, hx);
                char msg[96];
                _snprintf(msg, sizeof(msg) - 1, LocStr("\xD0\xA6\xD0\xB2\xD0\xB5\xD1\x82 #%s \xD1\x81\xD0\xBE\xD1\x85\xD1\x80\xD0\xB0\xD0\xBD\xD1\x91\xD0\xBD", "Accent #%s saved"), hx);
                msg[sizeof(msg) - 1] = '\0';
                ShowToast(msg, 2200);
            } else {
                ShowToast(LocStr("\xD0\x9E\xD1\x88\xD0\xB8\xD0\xB1\xD0\xBA\xD0\xB0 \xD1\x81\xD0\xBE\xD1\x85\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F!", "Save failed!"), 2000);
            }
            g_mode = MODE_CANVAS;
            return;
        }
        if (in.pressed & XINPUT_GAMEPAD_Y) {
            SaveAccentColor(g_accent_rgb);
            ExitToDash();
            return;
        }

        if (g_modal_sel < 10) {
            if (in.pressed & XINPUT_GAMEPAD_DPAD_LEFT)  { g_modal_sel = (g_modal_sel % 5 == 0) ? (g_modal_sel + 4) : (g_modal_sel - 1); g_accent_rgb = swatches[g_modal_sel].rgb; }
            if (in.pressed & XINPUT_GAMEPAD_DPAD_RIGHT) { g_modal_sel = (g_modal_sel % 5 == 4) ? (g_modal_sel - 4) : (g_modal_sel + 1); g_accent_rgb = swatches[g_modal_sel].rgb; }
            if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)    { g_modal_sel = (g_modal_sel < 5) ? 12 : (g_modal_sel - 5); if (g_modal_sel < 10) g_accent_rgb = swatches[g_modal_sel].rgb; }
            if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN)  { g_modal_sel = (g_modal_sel < 5) ? (g_modal_sel + 5) : 10; if (g_modal_sel < 10) g_accent_rgb = swatches[g_modal_sel].rgb; }
        } else {
            int chan = g_modal_sel - 10;  // 0=R, 1=G, 2=B
            int shift = (2 - chan) * 8;
            int val = static_cast<int>((g_accent_rgb >> shift) & 0xFFu);
            bool changed = false;
            if (in.pressed & XINPUT_GAMEPAD_DPAD_UP)    { g_modal_sel = (g_modal_sel == 10) ? 5 : (g_modal_sel - 1); }
            if (in.pressed & XINPUT_GAMEPAD_DPAD_DOWN)  { g_modal_sel = (g_modal_sel == 12) ? 0 : (g_modal_sel + 1); }
            if (in.pressed & XINPUT_GAMEPAD_DPAD_LEFT)  { val -= 8; changed = true; }
            if (in.pressed & XINPUT_GAMEPAD_DPAD_RIGHT) { val += 8; changed = true; }
            if (in.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER)  { val -= 1; changed = true; }
            if (in.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) { val += 1; changed = true; }
            if (changed) {
                if (val < 0) val = 0;
                if (val > 255) val = 255;
                g_accent_rgb = (g_accent_rgb & ~(0xFFu << shift)) | (static_cast<ULONG>(val) << shift);
            }
        }
        return;
    }
}

static void RenderFrame() {
    g_gfx.BeginFrame();

    AccentPalette pal;
    ComputeAccentPalette(g_accent_rgb, &pal);

    // 1-in-1 Xbox 360 Metro studio sweep grey gradient backdrop
    g_gfx.GradV(0,   0, 1280, 290, ARGB(255, 52, 55, 58),  ARGB(255, 138, 142, 147), 28);
    g_gfx.GradV(0, 290, 1280, 250, ARGB(255, 138, 142, 147), ARGB(255, 195, 198, 202), 22);
    g_gfx.GradV(0, 540, 1280, 180, ARGB(255, 195, 198, 202), ARGB(255, 159, 163, 168), 14);

    // Subtle floating edit indicator in top-right corner
    DashChannel* ch = CurCh();
    if (ch) {
        const TemplateDef* htpl = FindTemplate(ch->template_uri);
        char hdr[96];
        _snprintf(hdr, sizeof(hdr) - 1, "Metro360  •  %s", LocStr(htpl->name, htpl->name_en));
        hdr[sizeof(hdr) - 1] = '\0';
        g_gfx.TextUtf8(760, 28, 446, 28, hdr, FONT_15, ARGB(205, 240, 244, 248), ALIGN_RIGHT, true);
    }

    // Authentic stock Metro tab bar (clean lowercase, NO neon underline!)
    float tx = 152.0f;
    for (int i = 0; i < g_model.channel_count && i < 6; ++i) {
        bool act = (i == g_ch_idx);
        const char* label = g_model.channels[i].description;
        float tw = static_cast<float>(strlen(label)) * 10.5f + 22.0f;
        if (tw < 92.0f) tw = 92.0f;
        if (tw > 220.0f) tw = 220.0f;
        DWORD col = act ? ARGB(255, 255, 255, 255) : ARGB(155, 224, 228, 232);
        g_gfx.TextUtf8(tx, 86, tw, 44, label, act ? FONT_32B : FONT_26, col, ALIGN_LEFT, act);
        tx += tw + 18.0f;
    }

    // Subtle carousel peek tiles on far left & right edges (exact stock dash.xex look!)
    if (g_mode == MODE_CANVAS) {
        g_gfx.Rect(-96, 174, 130, 196, pal.peek_top);
        g_gfx.Rect(-96, 374, 130, 196, pal.peek_bot);
        g_gfx.Rect(1246, 174, 130, 196, pal.peek_top);
        g_gfx.Rect(1246, 374, 130, 196, pal.peek_bot);
    }

    // Center live XUR8 tile grid (shifts left when Inspector is open)
    if (ch && ch->definition_path[0]) {
        g_gfx.SoftShadow(320, 236, 640, 240);
        g_gfx.GradV(320, 236, 640, 240, pal.tile_top, pal.tile_bot, 10);
        g_gfx.Rect(320, 236, 640, 2, pal.sheen);
        g_gfx.Glyph("user", 640, 294, 48, ARGB(255, 255, 255, 255), 0);
        g_gfx.TextUtf8(344, 328, 592, 42, ch->description, FONT_26B, ARGB(255, 255, 255, 255), ALIGN_CENTER, true);
        g_gfx.TextUtf8(344, 376, 592, 32, LocStr("\xD0\x92\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB5\xD0\xBD\xD0\xBD\xD0\xB0\xD1\x8F \xD0\xB2\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0 Xbox 360", "Built-in Xbox 360 Tab"), FONT_18, ARGB(235, 245, 248, 250), ALIGN_CENTER, false);
        g_gfx.TextUtf8(344, 416, 592, 26, ch->definition_path, FONT_13, ARGB(190, 225, 235, 245), ALIGN_CENTER, false);
    } else if (ch) {
        const TemplateDef* tpl = FindTemplate(ch->template_uri);
        float area_w = (g_mode == MODE_INSPECTOR) ? 730.0f : 1030.0f;
        float area_x = (g_mode == MODE_INSPECTOR) ? 58.0f : 125.0f;
        float area_h = 412.0f;
        float sx = area_w / tpl->container_w;
        float sy = area_h / tpl->container_h;
        float sc = (sx < sy) ? sx : sy;
        float gw = tpl->container_w * sc;
        float gh = tpl->container_h * sc;
        float gx = area_x + (area_w - gw) * 0.5f;
        float gy = 166.0f + (area_h - gh) * 0.5f;

        // Draw non-focused tiles first, focused tile last on top with soft shadow
        for (int pass = 0; pass < 2; ++pass) {
            for (int i = 0; i < tpl->slot_count; ++i) {
                bool is_sel = (i == g_slot_idx);
                if ((pass == 0 && is_sel) || (pass == 1 && !is_sel)) continue;

                float target = is_sel ? 1.0f : 0.0f;
                g_focus_anim[i] += (target - g_focus_anim[i]) * 0.25f;
                float expand = g_focus_anim[i] * 9.0f;

                const SlotRect& sr = tpl->slots[i];
                float x = gx + sr.x * sc - expand;
                float y = gy + sr.y * sc - expand;
                float w = sr.w * sc + expand * 2.0f;
                float h = sr.h * sc + expand * 2.0f;

                if (i < ch->slot_count) {
                    const DashSlot* sl = &ch->slots[i];
                    bool is_swap = (i == g_swap_src);
                    if (is_sel) g_gfx.SoftShadow(x, y, w, h);

                    if (!sl->enabled) {
                        g_gfx.GradV(x, y, w, h, ARGB(230, 108, 114, 110), ARGB(230, 82, 88, 84), is_sel ? 10 : 4);
                    } else if (is_swap) {
                        g_gfx.GradV(x, y, w, h, ARGB(255, 238, 186, 36), ARGB(255, 178, 122, 14), 10);
                    } else if (is_sel) {
                        // Signature glossy Xbox 360 focused accent sheen (two-stop gradient, zero neon box!)
                        g_gfx.GradV(x, y, w, h * 0.55f, pal.focus_top, pal.focus_mid, 10);
                        g_gfx.GradV(x, y + h * 0.55f, w, h * 0.45f, pal.focus_mid, pal.focus_bot, 8);
                        g_gfx.Rect(x, y, w, 1.5f, pal.sheen);
                    } else {
                        // Stock flat Xbox 360 Metro accent tile
                        g_gfx.GradV(x, y, w, h, pal.tile_top, pal.tile_bot, 4);
                    }

                    // Crisp Phosphor Fill icon centered cleanly
                    float gsz = ((w < h) ? w : h) * 0.36f;
                    if (gsz > 82.0f) gsz = 82.0f;
                    if (gsz < 30.0f) gsz = 30.0f;
                    g_gfx.Glyph(GlyphForSlot(sl), x + w * 0.5f, y + h * 0.44f, gsz, ARGB(252, 255, 255, 255), pal.tile_top);

                    // Clean bottom-left label
                    g_gfx.TextUtf8(x + 14, y + h - 38, w - 26, 30, sl->description,
                                   (w > 220) ? FONT_21 : FONT_18, ARGB(255, 255, 255, 255), ALIGN_LEFT, is_sel);
                } else {
                    if (is_sel) g_gfx.SoftShadow(x, y, w, h);
                    g_gfx.Rect(x, y, w, h, ARGB(is_sel ? 105 : 48, 36, 40, 46));
                    g_gfx.RectOutline(x, y, w, h, is_sel ? 2.0f : 1.0f, is_sel ? ARGB(235, 255, 255, 255) : ARGB(110, 255, 255, 255));
                    g_gfx.DrawIconCode(0xE3D4, x + w * 0.5f, y + h * 0.5f, 38.0f, ARGB(is_sel ? 245 : 165, 255, 255, 255), true);
                }
            }
        }
    }

    // Floating circular Xbox 360 bottom legend directly on silver Metro floor (NO heavy black bar!)
    if (g_mode == MODE_CANVAS) {
        g_gfx.ButtonPill(38,   648, "A", LocStr("\xD0\x98\xD0\xB7\xD0\xBC.", "Edit"), ARGB(255, 56, 200, 40), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(148,  648, "X", LocStr("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xBC.", "Move"), ARGB(255, 42, 140, 232), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(274,  648, "Y", LocStr("\xD0\xA8\xD0\xB0\xD0\xB1\xD0\xBB.", "Tpl"), ARGB(255, 232, 184, 32), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(394,  648, "LT", LocStr("\xD0\x92\xD0\xBA\xD0\xBB.", "Tabs"), ARGB(255, 210, 216, 222), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(516,  648, "RT", LocStr("\xD0\x9F\xD1\x80\xD0\xB5\xD1\x81.", "Presets"), ARGB(255, 210, 216, 222), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(648,  648, "LS", LocStr("\xD0\x98\xD0\xB3\xD1\x80\xD1\x8B", "Games"), pal.focus_mid, ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(784,  648, "RS", LocStr("\xD0\xA6\xD0\xB2\xD0\xB5\xD1\x82", "Color"), pal.focus_mid, ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(914,  648, "LB/RB", LocStr("\xD0\x92\xD0\xBA\xD0\xBB.", "Tab"), ARGB(255, 210, 216, 222), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(1078, 648, "START", LocStr("\xD0\xA1\xD0\xBE\xD1\x85\xD1\x80.", "Save"), pal.badge, ARGB(255, 255, 255, 255));
    } else if (g_mode == MODE_ACCENT) {
        g_gfx.ButtonPill(74,  648, "A", LocStr("\xD0\xA1\xD0\xBE\xD1\x85\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB8\xD1\x82\xD1\x8C", "Save"), ARGB(255, 56, 200, 40), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(258, 648, "Y", LocStr("\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x82\xD1\x8C \xD0\xB2 \xD0\xB4\xD0\xB0\xD1\x88\xD0\xB5", "Apply to Dash"), ARGB(255, 232, 184, 32), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(510, 648, "B", LocStr("\xD0\x9E\xD1\x82\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xB0", "Cancel"), ARGB(255, 216, 56, 52), ARGB(255, 255, 255, 255));
    } else if (g_mode == MODE_LIBRARY) {
        g_gfx.ButtonPill(30,   648, "A", LocStr("\xD0\x9D\xD0\xB0\xD1\x81\xD1\x82\xD1\x80.", "Edit"), ARGB(255, 56, 200, 40), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(154,  648, "START", "+.xex", pal.badge, ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(298,  648, "X", LocStr("\xD0\xA1\xD0\xBA\xD0\xB0\xD0\xBD", "Scan"), ARGB(255, 42, 140, 232), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(416,  648, "Y", LocStr("\xD0\x92\xD1\x81\xD0\xB5 \xD0\xBE\xD0\xB1\xD0\xBB.", "Covers"), ARGB(255, 232, 184, 32), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(576,  648, "LT", LocStr("\xD0\x92 \xD0\xB4\xD0\xB0\xD1\x88", "Apply"), pal.focus_mid, ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(726,  648, "RT", LocStr("\xD0\xA3\xD0\xB4\xD0\xB0\xD0\xBB.", "Del"), ARGB(255, 216, 56, 52), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(872,  648, "LB/RB", LocStr("\xD0\xA0\xD0\xB0\xD0\xB7\xD0\xB4.", "Tab"), ARGB(255, 210, 216, 222), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(1062, 648, "B", LocStr("\xD0\x9D\xD0\xB0\xD0\xB7\xD0\xB0\xD0\xB4", "Back"), ARGB(255, 216, 56, 52), ARGB(255, 255, 255, 255));
    } else if (g_mode == MODE_LIB_EDIT) {
        g_gfx.ButtonPill(74,  648, "A", LocStr("\xD0\x92\xD1\x8B\xD0\xBF\xD0\xBE\xD0\xBB\xD0\xBD\xD0\xB8\xD1\x82\xD1\x8C", "Run"), ARGB(255, 56, 200, 40), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(250, 648, "B", LocStr("\xD0\x9D\xD0\xB0\xD0\xB7\xD0\xB0\xD0\xB4", "Back"), ARGB(255, 216, 56, 52), ARGB(255, 255, 255, 255));
    } else if (g_mode == MODE_LIB_BROWSE) {
        g_gfx.ButtonPill(74,  648, "A", LocStr("\xD0\x9E\xD1\x82\xD0\xBA\xD1\x80\xD1\x8B\xD1\x82\xD1\x8C / \xD0\x94\xD0\xBE\xD0\xB1\xD0\xB0\xD0\xB2\xD0\xB8\xD1\x82\xD1\x8C", "Open / Add"), ARGB(255, 56, 200, 40), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(360, 648, "X", LocStr("\xD0\x91\xD1\x8B\xD1\x81\xD1\x82\xD1\x80\xD1\x8B\xD0\xB9 \xD1\x81\xD0\xBF\xD0\xB8\xD1\x81\xD0\xBE\xD0\xBA", "Quick List"), ARGB(255, 42, 140, 232), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(620, 648, "B", LocStr("\xD0\x9D\xD0\xB0\xD0\xB7\xD0\xB0\xD0\xB4", "Back"), ARGB(255, 216, 56, 52), ARGB(255, 255, 255, 255));
    } else {
        g_gfx.ButtonPill(74,  648, "A", LocStr("\xD0\x92\xD1\x8B\xD0\xB1\xD1\x80\xD0\xB0\xD1\x82\xD1\x8C", "Select"), ARGB(255, 56, 200, 40), ARGB(255, 255, 255, 255));
        g_gfx.ButtonPill(242, 648, "B", LocStr("\xD0\x9D\xD0\xB0\xD0\xB7\xD0\xB0\xD0\xB4", "Back"), ARGB(255, 216, 56, 52), ARGB(255, 255, 255, 255));
    }

    // Slide-in Tile Inspector panel on right (with crisp Phosphor icons!)
    if (g_mode == MODE_INSPECTOR && ch && g_slot_idx < ch->slot_count) {
        DashSlot* sl = &ch->slots[g_slot_idx];
        g_gfx.SoftShadow(832, 126, 404, 496);
        g_gfx.Rect(832, 126, 404, 496, ARGB(246, 24, 28, 33));
        g_gfx.Rect(832, 126, 404, 4, pal.tile_top);
        g_gfx.TextUtf8(858, 144, 352, 32, LocStr("\xD0\x9D\xD0\xB0\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB9\xD0\xBA\xD0\xB0 \xD0\xBF\xD0\xBB\xD0\xB8\xD1\x82\xD0\xBA\xD0\xB8", "Tile Settings"), FONT_21B, ARGB(255, 255, 255, 255), ALIGN_LEFT, false);

        const char* labels[7] = {
            LocStr("\xD0\x9F\xD0\xBE\xD0\xB4\xD0\xBF\xD0\xB8\xD1\x81\xD1\x8C", "Label"),
            LocStr("\xD0\x94\xD0\xB5\xD0\xB9\xD1\x81\xD1\x82\xD0\xB2\xD0\xB8\xD0\xB5 (22 \xD1\x88\xD0\xB0\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xBD\xD0\xB0)", "Action (22 presets)"),
            LocStr("\xD0\x98\xD0\xBA\xD0\xBE\xD0\xBD\xD0\xBA\xD0\xB0 (68 \xD0\xB2\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB5\xD0\xBD\xD0\xBD\xD1\x8B\xD1\x85)", "Icon (68 built-in)"),
            LocStr("\xD0\x92\xD1\x8B\xD0\xB1\xD1\x80\xD0\xB0\xD1\x82\xD1\x8C .xex \xD1\x81 HDD", "Pick .xex from HDD"),
            sl->controller_required ? LocStr("\xD0\x93\xD0\xB5\xD0\xB9\xD0\xBC\xD0\xBF\xD0\xB0\xD0\xB4: \xD0\x94\xD0\x90", "Controller: YES") : LocStr("\xD0\x93\xD0\xB5\xD0\xB9\xD0\xBC\xD0\xBF\xD0\xB0\xD0\xB4: \xD0\x9D\xD0\x95\xD0\xA2", "Controller: NO"),
            sl->enabled ? LocStr("\xD0\xA1\xD0\xBE\xD1\x81\xD1\x82\xD0\xBE\xD1\x8F\xD0\xBD\xD0\xB8\xD0\xB5: \xD0\x90\xD0\x9A\xD0\xA2\xD0\x98\xD0\x92\xD0\x9D\xD0\x90", "Status: ENABLED") : LocStr("\xD0\xA1\xD0\xBE\xD1\x81\xD1\x82\xD0\xBE\xD1\x8F\xD0\xBD\xD0\xB8\xD0\xB5: \xD0\x9E\xD0\xA2\xD0\x9A\xD0\x9B", "Status: DISABLED"),
            LocStr("\xD0\xA3\xD0\xB4\xD0\xB0\xD0\xBB\xD0\xB8\xD1\x82\xD1\x8C \xD0\xBF\xD0\xBB\xD0\xB8\xD1\x82\xD0\xBA\xD1\x83", "Delete Tile")
        };
        const char* item_glyphs[7] = { "edit", "swap", "grid", "hdd", "gamepad", "check", "close" };
        for (int i = 0; i < 7; ++i) {
            bool act = (i == g_modal_sel);
            float iy = 196.0f + i * 54.0f;
            if (act) {
                if (i == 6) g_gfx.GradV(854, iy, 360, 44, ARGB(255, 206, 56, 52), ARGB(255, 148, 34, 32), 6);
                else        g_gfx.GradV(854, iy, 360, 44, pal.focus_top, pal.tile_bot, 6);
            } else {
                g_gfx.Rect(854, iy, 360, 44, ARGB(255, 36, 41, 48));
            }
            g_gfx.Glyph(item_glyphs[i], 880, iy + 22, 20, ARGB(245, 255, 255, 255), 0);
            g_gfx.TextUtf8(906, iy, 294, 44, labels[i], act ? FONT_18B : FONT_18, ARGB(255, 255, 255, 255), ALIGN_LEFT, act);
        }
    }

    // Center modal overlays for Templates / Actions / Icons / XEX / Tabs / Presets / Save / Accent
    if (g_mode == MODE_TEMPLATES) {
        g_gfx.Rect(0, 0, 1280, 720, ARGB(145, 0, 0, 0));
        g_gfx.SoftShadow(200, 134, 880, 456);
        g_gfx.Rect(200, 134, 880, 456, ARGB(248, 24, 28, 33));
        g_gfx.Rect(200, 134, 880, 4, pal.tile_top);
        g_gfx.TextUtf8(232, 154, 816, 36, LocStr("\xD0\x92\xD1\x8B\xD0\xB1\xD0\xBE\xD1\x80 \xD1\x88\xD0\xB0\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xBD\xD0\xB0 \xD1\x81\xD0\xB5\xD1\x82\xD0\xBA\xD0\xB8 (XUR8)", "Choose Grid Template (XUR8)"), FONT_26B, ARGB(255, 255, 255, 255), ALIGN_LEFT, false);

        int cnt = 0;
        const TemplateDef* ts = GetTemplates(&cnt);
        for (int i = 0; i < cnt; ++i) {
            int col = i % 3, row = i / 3;
            float bx = 236.0f + col * 276.0f;
            float by = 210.0f + row * 176.0f;
            bool act = (i == g_modal_sel);
            if (act) {
                g_gfx.SoftShadow(bx, by, 256, 156);
                g_gfx.GradV(bx, by, 256, 156, pal.card_bg_top, pal.card_bg_bot, 6);
                g_gfx.RectOutline(bx, by, 256, 156, 2.0f, pal.badge);
            } else {
                g_gfx.Rect(bx, by, 256, 156, ARGB(255, 36, 41, 48));
            }

            float sc = 216.0f / ts[i].container_w;
            float sy = 96.0f / ts[i].container_h;
            if (sy < sc) sc = sy;
            float ox = bx + (256.0f - ts[i].container_w * sc) * 0.5f;
            float oy = by + 16.0f + (96.0f - ts[i].container_h * sc) * 0.5f;
            for (int s = 0; s < ts[i].slot_count; ++s) {
                const SlotRect& sr = ts[i].slots[s];
                g_gfx.Rect(ox + sr.x * sc, oy + sr.y * sc, sr.w * sc - 1.5f, sr.h * sc - 1.5f,
                           act ? pal.focus_mid : pal.tile_top);
            }
            g_gfx.TextUtf8(bx + 10, by + 118, 236, 28, LocStr(ts[i].name, ts[i].name_en), act ? FONT_18B : FONT_18, ARGB(255, 255, 255, 255), ALIGN_CENTER, false);
        }
    } else if (g_mode == MODE_ICONS) {
        g_gfx.Rect(0, 0, 1280, 720, ARGB(155, 0, 0, 0));
        g_gfx.SoftShadow(190, 96, 900, 520);
        g_gfx.Rect(190, 96, 900, 520, ARGB(248, 24, 28, 33));
        g_gfx.Rect(190, 96, 900, 4, pal.tile_top);
        g_gfx.TextUtf8(220, 114, 840, 32, LocStr("\xD0\x92\xD1\x8B\xD0\xB1\xD0\xBE\xD1\x80 \xD0\xB8\xD0\xBA\xD0\xBE\xD0\xBD\xD0\xBA\xD0\xB8 (common://ico_64x_*)", "Choose Icon (common://ico_64x_*)"), FONT_21B, ARGB(255, 255, 255, 255), ALIGN_LEFT, false);

        int cnt = 0;
        const IconDef* icons = GetIcons(&cnt);
        int page_row = (g_modal_sel / 8);
        int start_row = (page_row > 4) ? (page_row - 4) : 0;
        for (int r = 0; r < 5; ++r) {
            for (int c = 0; c < 8; ++c) {
                int idx = (start_row + r) * 8 + c;
                if (idx >= cnt) break;
                float bx = 220.0f + c * 105.0f;
                float by = 160.0f + r * 86.0f;
                bool act = (idx == g_modal_sel);
                if (act) g_gfx.GradV(bx, by, 96, 76, pal.focus_top, pal.tile_bot, 6);
                else     g_gfx.Rect(bx, by, 96, 76, ARGB(255, 36, 41, 48));
                g_gfx.Glyph(icons[idx].glyph, bx + 48, by + 29, 32, ARGB(255, 255, 255, 255), 0);
                g_gfx.TextUtf8(bx + 4, by + 52, 88, 20, icons[idx].label, FONT_13, ARGB(235, 240, 244, 248), ALIGN_CENTER, false);
            }
        }
    } else if (g_mode == MODE_ACCENT) {
        g_gfx.Rect(0, 0, 1280, 720, ARGB(135, 0, 0, 0));
        g_gfx.SoftShadow(210, 114, 860, 496);
        g_gfx.Rect(210, 114, 860, 496, ARGB(248, 24, 28, 33));
        g_gfx.Rect(210, 114, 860, 5, pal.tile_top);

        char cur_hex[7];
        FormatAccentHex(g_accent_rgb, cur_hex);
        char hex_lbl[24];
        _snprintf(hex_lbl, sizeof(hex_lbl) - 1, "#%s", cur_hex);
        hex_lbl[sizeof(hex_lbl) - 1] = '\0';

        g_gfx.TextUtf8(242, 134, 560, 36, LocStr("\xD0\xA6\xD0\xB2\xD0\xB5\xD1\x82 \xD0\xB0\xD0\xBA\xD1\x86\xD0\xB5\xD0\xBD\xD1\x82\xD0\xB0 \xD0\xBA\xD0\xBE\xD0\xBD\xD1\x81\xD0\xBE\xD0\xBB\xD0\xB8", "Console Accent Color"), FONT_26B, ARGB(255, 255, 255, 255), ALIGN_LEFT, false);
        g_gfx.Rect(884, 136, 40, 32, pal.tile_top);
        g_gfx.RectOutline(884, 136, 40, 32, 1.5f, ARGB(220, 255, 255, 255));
        g_gfx.TextUtf8(932, 136, 112, 32, hex_lbl, FONT_21B, pal.badge, ALIGN_LEFT, false);

        int scnt = 0;
        const AccentPreset* swatches = GetAccentPresets(&scnt);
        for (int i = 0; i < scnt; ++i) {
            int col = i % 5, row = i / 5;
            float bx = 242.0f + col * 162.0f;
            float by = 192.0f + row * 94.0f;
            bool act = (i == g_modal_sel);
            bool cur = (swatches[i].rgb == g_accent_rgb);
            DWORD sw_col = ARGB(255, (swatches[i].rgb >> 16) & 0xFF, (swatches[i].rgb >> 8) & 0xFF, swatches[i].rgb & 0xFF);
            if (act) g_gfx.SoftShadow(bx - 3, by - 3, 152, 86);
            g_gfx.Rect(bx, by, 146, 80, sw_col);
            g_gfx.Rect(bx, by, 146, 2, ARGB(130, 255, 255, 255));
            if (act) g_gfx.RectOutline(bx - 3, by - 3, 152, 86, 3.0f, ARGB(255, 255, 255, 255));
            else if (cur) g_gfx.RectOutline(bx, by, 146, 80, 2.0f, ARGB(235, 255, 255, 255));
            if (cur) g_gfx.Glyph("check", bx + 126, by + 20, 20, ARGB(255, 255, 255, 255), sw_col);
            g_gfx.TextUtf8(bx + 8, by + 48, 130, 26, LocStr(swatches[i].name_ru, swatches[i].name_en), FONT_13, ARGB(255, 255, 255, 255), ALIGN_LEFT, true);
        }

        // Custom RGB sliders
        g_gfx.TextUtf8(242, 392, 796, 24, LocStr("\xD0\xA1\xD0\xB2\xD0\xBE\xD0\xB9 \xD1\x86\xD0\xB2\xD0\xB5\xD1\x82 RGB  (D-Pad \xC2\xB1" "8, LB/RB \xC2\xB1" "1)", "Custom RGB  (D-Pad +/-8, LB/RB +/-1)"), FONT_15, ARGB(200, 210, 220, 230), ALIGN_LEFT, false);
        const char* ch_names[3] = { "R", "G", "B" };
        const DWORD ch_cols[3] = { ARGB(255, 220, 62, 58), ARGB(255, 48, 198, 72), ARGB(255, 48, 136, 235) };
        for (int c = 0; c < 3; ++c) {
            int shift = (2 - c) * 8;
            int val = static_cast<int>((g_accent_rgb >> shift) & 0xFFu);
            float ry = 426.0f + c * 52.0f;
            bool act = (g_modal_sel == 10 + c);
            g_gfx.Rect(242, ry, 796, 40, act ? ARGB(255, 44, 52, 62) : ARGB(255, 32, 37, 44));
            if (act) g_gfx.RectOutline(242, ry, 796, 40, 2.0f, pal.badge);
            g_gfx.TextUtf8(258, ry, 34, 40, ch_names[c], FONT_18B, ARGB(255, 255, 255, 255), ALIGN_LEFT, false);
            g_gfx.Rect(300, ry + 12, 650, 16, ARGB(255, 18, 21, 26));
            float fill_w = (static_cast<float>(val) / 255.0f) * 650.0f;
            if (fill_w > 0.0f) g_gfx.Rect(300, ry + 12, fill_w, 16, ch_cols[c]);
            char vtxt[8];
            _snprintf(vtxt, sizeof(vtxt) - 1, "%d", val);
            vtxt[sizeof(vtxt) - 1] = '\0';
            g_gfx.TextUtf8(964, ry, 62, 40, vtxt, FONT_18B, ARGB(255, 255, 255, 255), ALIGN_RIGHT, false);
        }
    } else if (g_mode == MODE_LIBRARY) {
        g_gfx.Rect(0, 0, 1280, 634, ARGB(150, 0, 0, 0));
        g_gfx.SoftShadow(56, 82, 1168, 536);
        g_gfx.Rect(56, 82, 1168, 536, ARGB(248, 24, 28, 33));
        g_gfx.Rect(56, 82, 1168, 5, pal.tile_top);

        g_gfx.TextUtf8(80, 102, 460, 36, g_lib_apps_tab ? LocStr("\xD0\x91\xD0\xB8\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBE\xD1\x82\xD0\xB5\xD0\xBA\xD0\xB0 \xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xB9", "Apps Library") : LocStr("\xD0\x91\xD0\xB8\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBE\xD1\x82\xD0\xB5\xD0\xBA\xD0\xB0 \xD0\xB8\xD0\xB3\xD1\x80", "Games Library"), FONT_26B, ARGB(255, 255, 255, 255), ALIGN_LEFT, false);
        g_gfx.TextUtf8(540, 108, 250, 28, g_lib_apps_tab ? LocStr("\xD0\x98\xD0\xB3\xD1\x80\xD1\x8B | [\xD0\x9F\xD0\xA0\xD0\x98\xD0\x9B.]", "Games | [APPS]") : LocStr("[\xD0\x98\xD0\x93\xD0\xA0\xD0\xAB] | \xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB.", "[GAMES] | Apps"), FONT_15, pal.badge, ALIGN_RIGHT, false);
        // Divider between left list pane and right preview pane
        g_gfx.Rect(804, 102, 1.5f, 496, ARGB(110, 120, 134, 150));

        const char* want = g_lib_apps_tab ? "app" : "game";
        int fidx[kMaxLibraryItems];
        int fcnt = 0;
        for (int i = 0; i < g_lib_count; ++i) {
            if (_stricmp(g_lib[i].kind, want) == 0) fidx[fcnt++] = i;
        }
        if (fcnt == 0) {
            g_gfx.TextUtf8(80, 290, 710, 44, LocStr("\xD0\x9F\xD1\x83\xD1\x81\xD1\x82\xD0\xBE \xE2\x80\x94 START (+.xex) \xD0\xB8\xD0\xBB\xD0\xB8 X (\xD0\xA1\xD0\xBA\xD0\xB0\xD0\xBD)", "Empty — START (+.xex) or X (Scan)"), FONT_21, ARGB(190, 200, 210, 220), ALIGN_CENTER, false);
        } else {
            const int vis = 8;
            int start = (g_modal_sel >= vis) ? (g_modal_sel - vis + 1) : 0;
            for (int i = 0; i < vis && (start + i) < fcnt; ++i) {
                int list_pos = start + i;
                const LibraryEntry& it = g_lib[fidx[list_pos]];
                float iy = 158.0f + i * 54.0f;
                bool act = (list_pos == g_modal_sel);
                if (act) g_gfx.GradV(76, iy, 714, 48, pal.focus_top, pal.tile_bot, 6);
                else     g_gfx.Rect(76, iy, 714, 48, ARGB(255, 36, 41, 48));
                g_gfx.Glyph(g_lib_apps_tab ? "grid" : "gamepad", 102, iy + 24, 22, ARGB(255, 255, 255, 255), 0);
                g_gfx.TextUtf8(130, iy, 460, 48, it.title, act ? FONT_18B : FONT_18, ARGB(255, 255, 255, 255), ALIGN_LEFT, act);
                char meta[48];
                _snprintf(meta, sizeof(meta) - 1, "%s  %s", it.title_id[0] ? it.title_id : "XEX", it.cover[0] ? "[JPG]" : "[-]");
                meta[sizeof(meta) - 1] = '\0';
                g_gfx.TextUtf8(600, iy, 174, 48, meta, FONT_15, it.cover[0] ? pal.badge : ARGB(175, 190, 200, 210), ALIGN_RIGHT, false);
            }

            // Right preview pane for selected item
            int sel_pos = (g_modal_sel >= 0 && g_modal_sel < fcnt) ? g_modal_sel : 0;
            const LibraryEntry& sel = g_lib[fidx[sel_pos]];
            bool is_app = (_stricmp(sel.kind, "app") == 0);
            float cw = is_app ? 210.0f : 182.0f;
            float ch_h = is_app ? 210.0f : 250.0f;
            float cx = 816.0f + (388.0f - cw) * 0.5f;
            float cy = is_app ? 156.0f : 136.0f;
            g_gfx.SoftShadow(cx, cy, cw, ch_h);
            bool drew = false;
            if (sel.cover[0]) {
                char uri[160];
                _snprintf(uri, sizeof(uri) - 1, "file://metro360:/covers/%s", sel.cover);
                uri[sizeof(uri) - 1] = '\0';
                drew = g_gfx.DrawCoverImage(uri, cx, cy, cw, ch_h);
            }
            if (!drew) {
                g_gfx.GradV(cx, cy, cw, ch_h, pal.tile_top, pal.tile_bot, 8);
                DashSlot tmp;
                ZeroMemory(&tmp, sizeof(tmp));
                _snprintf(tmp.icon, sizeof(tmp.icon) - 1, "%s", sel.icon);
                g_gfx.Glyph(GlyphForSlot(&tmp), cx + cw * 0.5f, cy + ch_h * 0.5f, 68, ARGB(255, 255, 255, 255), 0);
            }
            g_gfx.RectOutline(cx, cy, cw, ch_h, 1.5f, ARGB(150, 255, 255, 255));

            g_gfx.TextUtf8(824, 410, 372, 36, sel.title, FONT_21B, ARGB(255, 255, 255, 255), ALIGN_CENTER, false);
            char info_line[64];
            _snprintf(info_line, sizeof(info_line) - 1, "%s  •  %s",
                      is_app ? LocStr("\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xB5", "App")
                             : LocStr("\xD0\x98\xD0\xB3\xD1\x80\xD0\xB0", "Game"),
                      sel.title_id[0] ? sel.title_id : "XEX");
            info_line[sizeof(info_line) - 1] = '\0';
            g_gfx.TextUtf8(824, 448, 372, 26, info_line, FONT_15, pal.badge, ALIGN_CENTER, false);
            g_gfx.TextUtf8(824, 480, 372, 64, sel.launch, FONT_13, ARGB(190, 205, 215, 225), ALIGN_CENTER, false);
            g_gfx.TextUtf8(824, 558, 372, 30, LocStr("A — \xD0\x9D\xD0\xB0\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB9\xD0\xBA\xD0\xB8 / \xD0\x9E\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD0\xB0", "A — Settings / Cover"), FONT_15, ARGB(220, 240, 246, 250), ALIGN_CENTER, false);
        }
    } else if (g_mode == MODE_LIB_EDIT && g_lib_edit_idx >= 0 && g_lib_edit_idx < g_lib_count) {
        const LibraryEntry& it = g_lib[g_lib_edit_idx];
        bool is_app = (_stricmp(it.kind, "app") == 0);
        g_gfx.Rect(0, 0, 1280, 634, ARGB(155, 0, 0, 0));
        g_gfx.SoftShadow(170, 76, 940, 548);
        g_gfx.Rect(170, 76, 940, 548, ARGB(248, 24, 28, 33));
        g_gfx.Rect(170, 76, 940, 5, pal.tile_top);

        g_gfx.TextUtf8(202, 94, 876, 36, it.title, FONT_26B, ARGB(255, 255, 255, 255), ALIGN_LEFT, false);

        // Left preview card inside inspector modal
        float cw = is_app ? 200.0f : 182.0f;
        float ch_h = is_app ? 200.0f : 250.0f;
        float cx = 206.0f + (250.0f - cw) * 0.5f;
        float cy = 152.0f;
        bool drew = false;
        if (it.cover[0]) {
            char uri[160];
            _snprintf(uri, sizeof(uri) - 1, "file://metro360:/covers/%s", it.cover);
            uri[sizeof(uri) - 1] = '\0';
            drew = g_gfx.DrawCoverImage(uri, cx, cy, cw, ch_h);
        }
        if (!drew) {
            g_gfx.GradV(cx, cy, cw, ch_h, pal.tile_top, pal.tile_bot, 8);
            DashSlot tmp;
            ZeroMemory(&tmp, sizeof(tmp));
            _snprintf(tmp.icon, sizeof(tmp.icon) - 1, "%s", it.icon);
            g_gfx.Glyph(GlyphForSlot(&tmp), cx + cw * 0.5f, cy + ch_h * 0.5f, 68, ARGB(255, 255, 255, 255), 0);
        }
        g_gfx.RectOutline(cx, cy, cw, ch_h, 1.5f, ARGB(150, 255, 255, 255));
        g_gfx.TextUtf8(196, 418, 270, 26, it.title_id[0] ? it.title_id : "NO TITLEID", FONT_15B, pal.badge, ALIGN_CENTER, false);
        g_gfx.TextUtf8(196, 450, 270, 72, it.launch, FONT_13, ARGB(190, 205, 215, 225), ALIGN_CENTER, false);

        const char* labels[9] = {
            LocStr("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB8\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB0\xD1\x82\xD1\x8C", "Rename"),
            LocStr("\xD0\x98\xD0\xB7\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x82\xD1\x8C TitleID (8 hex)", "Edit TitleID (8 hex)"),
            LocStr("\xD0\x92\xD1\x8B\xD0\xB1\xD1\x80\xD0\xB0\xD1\x82\xD1\x8C .xex \xD1\x81 HDD/USB", "Browse .xex (HDD/USB)"),
            LocStr("\xD0\xA1\xD0\xBA\xD0\xB0\xD1\x87\xD0\xB0\xD1\x82\xD1\x8C \xD0\xBE\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD1\x83 (Xbox CDN)", "Download Cover (Xbox CDN)"),
            LocStr("\xD0\x92\xD1\x8B\xD0\xB1\xD1\x80\xD0\xB0\xD1\x82\xD1\x8C \xD0\xB8\xD0\xBA\xD0\xBE\xD0\xBD\xD0\xBA\xD1\x83 (68)", "Choose Icon (68)"),
            LocStr("\xD0\xA3\xD0\xB1\xD1\x80\xD0\xB0\xD1\x82\xD1\x8C \xD0\xBE\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD1\x83", "Clear Cover"),
            is_app ? LocStr("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xBD\xD0\xB5\xD1\x81\xD1\x82\xD0\xB8 \xD0\xB2 \xD0\x98\xD0\xB3\xD1\x80\xD1\x8B", "Move to Games")
                   : LocStr("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xBD\xD0\xB5\xD1\x81\xD1\x82\xD0\xB8 \xD0\xB2 \xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Move to Apps"),
            LocStr("\xD0\x97\xD0\xB0\xD0\xBA\xD1\x80\xD0\xB5\xD0\xBF\xD0\xB8\xD1\x82\xD1\x8C \xD0\xB2 \xD0\xB4\xD0\xB0\xD1\x88\xD0\xB1\xD0\xBE\xD1\x80\xD0\xB4", "Pin to Dashboard Tab"),
            LocStr("\xD0\xA3\xD0\xB4\xD0\xB0\xD0\xBB\xD0\xB8\xD1\x82\xD1\x8C \xD0\xB8\xD0\xB7 \xD0\xB1\xD0\xB8\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBE\xD1\x82\xD0\xB5\xD0\xBA\xD0\xB8", "Delete from Library"),
        };
        const char* glyphs[9] = { "edit", "gear", "folder", "image", "grid", "ban", "swap", "pin", "close" };
        for (int i = 0; i < 9; ++i) {
            bool act = (i == g_modal_sel);
            float iy = 148.0f + i * 50.0f;
            if (act) {
                if (i == 8) g_gfx.GradV(490, iy, 588, 44, ARGB(255, 206, 56, 52), ARGB(255, 148, 34, 32), 6);
                else        g_gfx.GradV(490, iy, 588, 44, pal.focus_top, pal.tile_bot, 6);
            } else {
                g_gfx.Rect(490, iy, 588, 44, ARGB(255, 36, 41, 48));
            }
            g_gfx.Glyph(glyphs[i], 516, iy + 22, 20, ARGB(255, 255, 255, 255), 0);
            g_gfx.TextUtf8(544, iy, 514, 44, labels[i], act ? FONT_18B : FONT_18, ARGB(255, 255, 255, 255), ALIGN_LEFT, act);
        }
    } else if (g_mode == MODE_LIB_BROWSE) {
        g_gfx.Rect(0, 0, 1280, 634, ARGB(155, 0, 0, 0));
        g_gfx.SoftShadow(190, 96, 900, 520);
        g_gfx.Rect(190, 96, 900, 520, ARGB(248, 24, 28, 33));
        g_gfx.Rect(190, 96, 900, 5, pal.tile_top);

        g_gfx.TextUtf8(222, 114, 420, 34, g_lib_apps_tab ? LocStr("\xD0\x92\xD1\x8B\xD0\xB1\xD1\x80\xD0\xB0\xD1\x82\xD1\x8C .xex (\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xB5)", "Pick .xex (App)") : LocStr("\xD0\x92\xD1\x8B\xD0\xB1\xD1\x80\xD0\xB0\xD1\x82\xD1\x8C .xex (\xD0\xB8\xD0\xB3\xD1\x80\xD0\xB0)", "Pick .xex (Game)"), FONT_21B, ARGB(255, 255, 255, 255), ALIGN_LEFT, false);
        const char* cur_p = g_browse_dir[0] ? g_browse_dir : "hdd1:\\ / usb0:\\";
        g_gfx.TextUtf8(222, 146, 836, 22, cur_p, FONT_13, pal.badge, ALIGN_LEFT, false);

        if (g_browse_count == 0) {
            g_gfx.TextUtf8(222, 310, 836, 40, LocStr("\xD0\x9F\xD1\x83\xD1\x81\xD1\x82\xD0\xBE (\xD0\xBD\xD0\xB5\xD1\x82 \xD0\xBF\xD0\xB0\xD0\xBF\xD0\xBE\xD0\xBA \xD0\xB8\xD0\xBB\xD0\xB8 .xex)", "Empty (no folders or .xex)"), FONT_21, ARGB(190, 200, 210, 220), ALIGN_CENTER, false);
        } else {
            const int vis = 8;
            int start = (g_modal_sel >= vis) ? (g_modal_sel - vis + 1) : 0;
            for (int i = 0; i < vis && (start + i) < g_browse_count; ++i) {
                int idx = start + i;
                const BrowseEntry& be = g_browse[idx];
                float iy = 180.0f + i * 50.0f;
                bool act = (idx == g_modal_sel);
                if (act) g_gfx.GradV(222, iy, 836, 44, pal.focus_top, pal.tile_bot, 6);
                else     g_gfx.Rect(222, iy, 836, 44, ARGB(255, 36, 41, 48));
                g_gfx.Glyph(be.is_dir ? "folder" : "hdd", 248, iy + 22, 20, be.is_dir ? pal.badge : ARGB(255, 255, 255, 255), 0);
                g_gfx.TextUtf8(276, iy, 680, 44, be.name, act ? FONT_18B : FONT_18, ARGB(255, 255, 255, 255), ALIGN_LEFT, act);
                g_gfx.TextUtf8(960, iy, 80, 44, be.is_dir ? "[DIR]" : "[XEX]", FONT_13, ARGB(185, 205, 215, 225), ALIGN_RIGHT, false);
            }
        }
    } else if (g_mode == MODE_ACTIONS || g_mode == MODE_XEX || g_mode == MODE_LIB_ADD_XEX || g_mode == MODE_TABS || g_mode == MODE_PRESETS || g_mode == MODE_SAVE_MENU) {
        g_gfx.Rect(0, 0, 1280, 720, ARGB(150, 0, 0, 0));
        g_gfx.SoftShadow(300, 118, 680, 486);
        g_gfx.Rect(300, 118, 680, 486, ARGB(248, 24, 28, 33));
        g_gfx.Rect(300, 118, 680, 4, pal.tile_top);

        const char* title = "";
        int cnt = 0;
        if (g_mode == MODE_ACTIONS)     { title = LocStr("\xD0\x94\xD0\xB5\xD0\xB9\xD1\x81\xD1\x82\xD0\xB2\xD0\xB8\xD0\xB5 \xD0\xBF\xD0\xBB\xD0\xB8\xD1\x82\xD0\xBA\xD0\xB8", "Tile Action"); GetActions(&cnt); }
        if (g_mode == MODE_XEX)         { title = LocStr("\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F .xex \xD0\xBD\xD0\xB0 HDD", "HDD .xex Apps"); cnt = g_xex_count; }
        if (g_mode == MODE_LIB_ADD_XEX) { title = LocStr("\xD0\x94\xD0\xBE\xD0\xB1\xD0\xB0\xD0\xB2\xD0\xB8\xD1\x82\xD1\x8C .xex \xD0\xB2 \xD0\xB1\xD0\xB8\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBE\xD1\x82\xD0\xB5\xD0\xBA\xD1\x83", "Add .xex to Library"); cnt = g_xex_count; }
        if (g_mode == MODE_TABS)      { title = LocStr("\xD0\xA3\xD0\xBF\xD1\x80\xD0\xB0\xD0\xB2\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xB5 \xD0\xB2\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD0\xB0\xD0\xBC\xD0\xB8", "Manage Tabs"); cnt = 4; }
        if (g_mode == MODE_PRESETS)   { title = LocStr("\xD0\x97\xD0\xB0\xD0\xB3\xD1\x80\xD1\x83\xD0\xB7\xD0\xB8\xD1\x82\xD1\x8C \xD0\xBF\xD1\x80\xD0\xB5\xD1\x81\xD0\xB5\xD1\x82", "Load Preset"); cnt = g_preset_count; }
        if (g_mode == MODE_SAVE_MENU) { title = LocStr("\xD0\xA1\xD0\xBE\xD1\x85\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB8\xD1\x82\xD1\x8C \xD0\xB8 \xD0\xBF\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x82\xD1\x8C", "Save & Apply"); cnt = 5; }

        g_gfx.TextUtf8(330, 138, 620, 34, title, FONT_26B, ARGB(255, 255, 255, 255), ALIGN_LEFT, false);

        const int vis = 8;
        int start = (g_modal_sel >= vis) ? (g_modal_sel - vis + 1) : 0;
        const char* tab_items[4] = {
            LocStr("\xD0\x94\xD0\xBE\xD0\xB1\xD0\xB0\xD0\xB2\xD0\xB8\xD1\x82\xD1\x8C \xD0\xB2\xD0\xBA\xD0\xBB\xD0\xB0\xD0\xB4\xD0\xBA\xD1\x83", "Add Tab"),
            LocStr("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB8\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB0\xD1\x82\xD1\x8C \xD1\x82\xD0\xB5\xD0\xBA\xD1\x83\xD1\x89\xD1\x83\xD1\x8E", "Rename Current Tab"),
            LocStr("\xD0\xA1\xD0\xB4\xD0\xB5\xD0\xBB\xD0\xB0\xD1\x82\xD1\x8C \xD1\x81\xD1\x82\xD0\xB0\xD1\x80\xD1\x82\xD0\xBE\xD0\xB2\xD0\xBE\xD0\xB9", "Set as Startup Tab"),
            LocStr("\xD0\xA3\xD0\xB4\xD0\xB0\xD0\xBB\xD0\xB8\xD1\x82\xD1\x8C \xD1\x82\xD0\xB5\xD0\xBA\xD1\x83\xD1\x89\xD1\x83\xD1\x8E", "Delete Current Tab")
        };
        const char* save_items[5] = {
            LocStr("\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x82\xD1\x8C \xD0\xB8 \xD0\xB2\xD0\xB5\xD1\x80\xD0\xBD\xD1\x83\xD1\x82\xD1\x8C\xD1\x81\xD1\x8F \xD0\xB2 \xD0\xB4\xD0\xB0\xD1\x88\xD0\xB1\xD0\xBE\xD1\x80\xD0\xB4", "Apply & Return to Dashboard"),
            LocStr("\xD0\x98\xD0\xB3\xD1\x80\xD1\x8B \xD0\xB8 \xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F (\xD0\xBE\xD0\xB1\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xBA\xD0\xB8)", "Games & Apps (Covers)"),
            LocStr("\xD0\xA6\xD0\xB2\xD0\xB5\xD1\x82 \xD0\xB0\xD0\xBA\xD1\x86\xD0\xB5\xD0\xBD\xD1\x82\xD0\xB0 \xD0\xBA\xD0\xBE\xD0\xBD\xD1\x81\xD0\xBE\xD0\xBB\xD0\xB8", "Console Accent Color"),
            LocStr("\xD0\xA1\xD0\xBE\xD1\x85\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB8\xD1\x82\xD1\x8C \xD0\xBA\xD0\xB0\xD0\xBA \xD0\xBF\xD1\x80\xD0\xB5\xD1\x81\xD0\xB5\xD1\x82 (+ JPEG-\xD0\xBF\xD1\x80\xD0\xB5\xD0\xB2\xD1\x8C\xD1\x8E)", "Save as Preset (+ JPEG preview)"),
            LocStr("\xD0\x92\xD1\x8B\xD0\xB9\xD1\x82\xD0\xB8 \xD0\xB1\xD0\xB5\xD0\xB7 \xD1\x81\xD0\xBE\xD1\x85\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Exit Without Saving")
        };

        if (cnt == 0) {
            g_gfx.TextUtf8(330, 220, 620, 40, LocStr("\xD0\xA1\xD0\xBF\xD0\xB8\xD1\x81\xD0\xBE\xD0\xBA \xD0\xBF\xD1\x83\xD1\x81\xD1\x82", "List is empty"), FONT_21, ARGB(190, 200, 210, 220), ALIGN_CENTER, false);
        }
        for (int i = 0; i < vis && (start + i) < cnt; ++i) {
            int idx = start + i;
            float iy = 188.0f + i * 48.0f;
            bool act = (idx == g_modal_sel);
            const char* txt = "";
            if (g_mode == MODE_ACTIONS)     { int ac = 0; const ActionPreset& ap = GetActions(&ac)[idx]; txt = LocStr(ap.label, ap.label_en); }
            if (g_mode == MODE_XEX || g_mode == MODE_LIB_ADD_XEX) { txt = g_xex_list[idx].label; }
            if (g_mode == MODE_TABS)      { txt = tab_items[idx]; }
            if (g_mode == MODE_PRESETS)   { txt = g_presets[idx].title; }
            if (g_mode == MODE_SAVE_MENU) { txt = save_items[idx]; }

            if (act) g_gfx.GradV(326, iy, 628, 42, pal.focus_top, pal.tile_bot, 6);
            else     g_gfx.Rect(326, iy, 628, 42, ARGB(255, 36, 41, 48));
            g_gfx.TextUtf8(348, iy, 588, 42, txt, act ? FONT_18B : FONT_18, ARGB(255, 255, 255, 255), ALIGN_LEFT, act);
        }
    }

    // Floating status toast
    if (g_toast[0] && GetTickCount() < g_toast_until) {
        g_gfx.SoftShadow(420, 22, 440, 42);
        g_gfx.Rect(420, 22, 440, 42, ARGB(242, 20, 24, 28));
        g_gfx.Rect(420, 22, 4, 42, pal.focus_mid);
        g_gfx.TextUtf8(436, 22, 412, 42, g_toast, FONT_18B, ARGB(255, 246, 250, 252), ALIGN_CENTER, false);
    }

    g_gfx.EndFrame();
}

}  // namespace

int main(void) {
    EditorMountAll();
    DeleteFileA("metro360:\\editor.log");
    EditorLog("MetroLayoutEditor starting (xsdk Xenos GPU)...");

    if (!g_gfx.Init()) {
        EditorLog("Graphics init failed, returning to dash");
        return 1;
    }

    char* xml = NULL;
    DWORD xsz = 0;
    if (LoadFileToBuffer("metro360:\\dashhome.xml", &xml, &xsz) && ParseDashHomeXml(xml, &g_model)) {
        EditorLog("Loaded metro360:\\dashhome.xml (%lu B, %d channels)", static_cast<unsigned long>(xsz), g_model.channel_count);
        free(xml);
    } else {
        if (xml) free(xml);
        EditorLog("Could not load dashhome.xml, using defaults");
        InitDefaultManifest(&g_model, "epix://template6hd.xur");
    }

    memset(g_focus_anim, 0, sizeof(g_focus_anim));
    g_accent_rgb = LoadAccentColor();
    char acc_hex[7];
    FormatAccentHex(g_accent_rgb, acc_hex);
    EditorLog("Console language: ru=%d, accent=#%s", IsConsoleRussian() ? 1 : 0, acc_hex);

    // Check if launched directly from "Мои игры" / "Приложения" (+ Manage / Covers)
    char* mode_buf = NULL;
    DWORD mode_sz = 0;
    if (LoadFileToBuffer("metro360:\\editor_mode.txt", &mode_buf, &mode_sz) && mode_buf) {
        DeleteFileA("metro360:\\editor_mode.txt");
        if (_strnicmp(mode_buf, "games", 5) == 0 || _strnicmp(mode_buf, "apps", 4) == 0) {
            g_launched_for_library = true;
            g_lib_apps_tab = (_strnicmp(mode_buf, "apps", 4) == 0);
            g_lib_count = LoadLibraryJson(g_lib, kMaxLibraryItems);
            g_mode = MODE_LIBRARY;
            g_modal_sel = 0;
            EditorLog("Direct library mode: %s (%d items)", g_lib_apps_tab ? "apps" : "games", g_lib_count);
        }
        free(mode_buf);
    }

    if (!g_launched_for_library) {
        ShowToast(LocStr("Metro360 Layout Editor \xD0\xB3\xD0\xBE\xD1\x82\xD0\xBE\xD0\xB2", "Metro360 Layout Editor ready"), 2200);
    }

    for (;;) {
        xsdk_system_ui_open();
        PollKeyboard();
        InputState in = ReadInput();
        UpdateLogic(in);
        RenderFrame();
    }
    return 0;
}
