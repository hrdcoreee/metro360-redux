#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    kMaxChannels      = 8,
    kMaxSlots         = 12,
    kMaxTemplates     = 6,
    kMaxIcons         = 68,
    kMaxActions       = 23,
    kMaxPresets       = 28,
    kMaxXexEntries    = 128,
    kMaxLibraryItems  = 128,
    kMaxBrowseEntries = 128,
};

struct SlotRect {
    int   index;
    float x, y, w, h;
    bool  hero;
};

struct TemplateDef {
    const char* uri;
    const char* key;
    const char* name;
    const char* name_en;
    const char* short_label;
    float       container_w;
    float       container_h;
    int         slot_count;
    SlotRect    slots[9];
};

struct IconDef {
    const char* path;
    const char* label;
    const char* glyph;
};

struct ActionPreset {
    const char* id;
    const char* label;
    const char* label_en;
    bool        is_definition;
    const char* definition_path;
    const char* cmd;
    const char* param;
    const char* param2;
    const char* icon;
    const char* default_desc;
    const char* default_desc_en;
    const char* default_name;
    bool        controller_required;
};

struct DashSlot {
    char name[64];
    char description[128];
    char icon[96];
    char shallow_img[128];
    char definition_path[96];
    char cmd[64];
    char param[192];
    char param2[128];
    bool controller_required;
    bool enabled;
};

struct DashChannel {
    char     id[32];
    char     description[96];
    char     template_uri[64];
    char     vui_context[32];
    char     definition_path[96];
    int      slot_count;
    DashSlot slots[kMaxSlots];
};

struct DashManifest {
    char        id[32];
    char        default_channel_id[32];
    int         channel_count;
    DashChannel channels[kMaxChannels];
};

struct PresetInfo {
    char id[48];
    char title[96];
    char file[64];
    char preview[64];
};

struct XexEntry {
    char label[64];
    char path[160];
};

struct BrowseEntry {
    char name[96];
    char full_path[220];
    bool is_dir;
};

struct LibraryEntry {
    char id[48];
    char kind[8];      // "game" or "app"
    char title[96];
    char launch[220];
    char title_id[12];
    char cover[64];
    char icon[96];
};

struct AccentPreset {
    const char* hex;
    uint32_t    rgb;
    const char* name_ru;
    const char* name_en;
};

struct AccentPalette {
    uint32_t tile_top;
    uint32_t tile_bot;
    uint32_t hero;
    uint32_t focus_top;
    uint32_t focus_mid;
    uint32_t focus_bot;
    uint32_t sheen;
    uint32_t badge;
    uint32_t peek_top;
    uint32_t peek_bot;
    uint32_t card_bg_top;
    uint32_t card_bg_bot;
};

bool                IsConsoleRussian();
const char*         LocStr(const char* ru, const char* en);
const TemplateDef*  GetTemplates(int* out_count);
const TemplateDef*  FindTemplate(const char* uri_or_key);
const IconDef*      GetIcons(int* out_count);
const char*         GlyphForSlot(const DashSlot* slot);
const ActionPreset* GetActions(int* out_count);
const char*         ResolveDisplayText(const char* raw);

const AccentPreset* GetAccentPresets(int* out_count);
uint32_t            LoadAccentColor();
bool                SaveAccentColor(uint32_t rgb);
void                FormatAccentHex(uint32_t rgb, char out[7]);
void                ComputeAccentPalette(uint32_t base_rgb, AccentPalette* out);

void InitDefaultSlot(DashSlot* slot, const ActionPreset* action);
void InitDefaultManifest(DashManifest* m, const char* home_template);

bool LoadFileToBuffer(const char* path, char** out_buf, uint32_t* out_size);
bool WriteFileAtomic(const char* path, const void* data, uint32_t size);

bool ParseDashHomeXml(const char* xml, DashManifest* out_manifest);
bool BuildDashHomeXml(const DashManifest* m, char* out_buf, size_t out_cap, uint32_t* out_len);
bool RebuildLayoutsManifest(const PresetInfo* presets, int preset_count);

int  ScanPresets(PresetInfo* out_list, int max_count);
bool SavePresetWithPreview(const char* id, const char* title, const DashManifest* m, bool also_active);
int  ScanHddXexFiles(XexEntry* out_list, int max_count);

bool RenderPresetPreviewJpeg(const DashManifest* m, const char* title, const char* out_path, uint32_t accent_rgb);
void SanitizeId(const char* in, char* out, size_t out_cap);

int  LoadLibraryJson(LibraryEntry* out_items, int max_count);
bool SaveLibraryJson(const LibraryEntry* items, int count);
int  ScanConsoleMedia(LibraryEntry* out_items, int count, int max_count);
bool DownloadXboxCoverHttp(const char* title_id, const char* out_jpg_path);
bool ReadXexTitleIdEd(const char* xex_path, char out_tid[9]);
int  ListDirForXex(const char* dir_path, BrowseEntry* out_list, int max_count);
void InferTitleFromXexPath(const char* xex_path, char* out_title, size_t cap);
