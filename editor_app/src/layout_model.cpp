#include "layout_model.h"
#include "kernel_mount.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

namespace {

// Exact pixel-verified geometry extracted from dash.xex 2.0.17559.0 XUR8 headers.
const TemplateDef kTemplates[kMaxTemplates] = {
    {
        "epix://template6hd.xur", "template6hd", "\xD0\xA1\xD0\xB5\xD1\x82\xD0\xBA\xD0\xB0 4x2", "4x2 Grid", "4x2",
        800.0f, 398.0f, 8,
        {
            {1,   0,   0, 197, 197, false}, {2, 201,   0, 197, 197, false},
            {3, 402,   0, 197, 197, false}, {4, 603,   0, 197, 197, false},
            {5,   0, 201, 197, 197, false}, {6, 201, 201, 197, 197, false},
            {7, 402, 201, 197, 197, false}, {8, 603, 201, 197, 197, false},
            {0,0,0,0,0,false}
        }
    },
    {
        "epix://Template1HD.xur", "template1hd", "\xD0\x9A\xD0\xBB\xD0\xB0\xD1\x81\xD1\x81\xD0\xB8\xD0\xBA\xD0\xB0 Metro", "Classic Metro", "9",
        822.0f, 398.0f, 9,
        {
            {1,   0,   0, 174, 130, false}, {2, 178,   0, 466, 264, true},
            {3, 648,   0, 174, 130, false}, {4,   0, 134, 174, 130, false},
            {5, 648, 134, 174, 130, false}, {6,   0, 268, 174, 130, false},
            {7, 178, 268, 231, 130, false}, {8, 412, 268, 231, 130, false},
            {9, 648, 268, 174, 130, false}
        }
    },
    {
        "epix://Template17HD.xur", "template17hd", "\xD0\x93\xD0\xB5\xD1\x80\xD0\xBE\xD0\xB9 \xD0\xBF\xD0\xBE \xD1\x86\xD0\xB5\xD0\xBD\xD1\x82\xD1\x80\xD1\x83", "Center Hero", "6",
        777.0f, 398.0f, 6,
        {
            {1,   0,   0, 174, 130, false}, {2, 178,   0, 398, 398, true},
            {3, 580,   0, 197, 197, false}, {4,   0, 134, 174, 130, false},
            {5,   0, 268, 174, 130, false}, {6, 580, 201, 197, 197, false},
            {0,0,0,0,0,false}, {0,0,0,0,0,false}, {0,0,0,0,0,false}
        }
    },
    {
        "epix://Template4HD.xur", "template4hd", "3 \xD1\x81\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0 + 2x2", "3 Left + 2x2", "7",
        708.0f, 398.0f, 7,
        {
            {1,   0,   0, 174, 130, false}, {2, 178,   0, 263, 197, false},
            {3, 445,   0, 263, 197, false}, {4,   0, 134, 174, 130, false},
            {5,   0, 268, 174, 130, false}, {6, 178, 201, 263, 197, false},
            {7, 445, 201, 263, 197, false}, {0,0,0,0,0,false}, {0,0,0,0,0,false}
        }
    },
    {
        "epix://Template16HD.xur", "template16hd", "\xD0\x93\xD0\xB5\xD1\x80\xD0\xBE\xD0\xB9 \xD1\x81\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0", "Left Hero", "5",
        800.0f, 398.0f, 5,
        {
            {1,   0,   0, 398, 398, true},  {2, 402,   0, 197, 197, false},
            {3, 603,   0, 197, 197, false}, {4, 402, 201, 197, 197, false},
            {5, 603, 201, 197, 197, false}, {0,0,0,0,0,false},
            {0,0,0,0,0,false}, {0,0,0,0,0,false}, {0,0,0,0,0,false}
        }
    },
    {
        "epix://TemplateOffline1HD.xur", "templateoffline1hd", "\xD0\x9E\xD1\x84\xD0\xBB\xD0\xB0\xD0\xB9\xD0\xBD-\xD0\xBA\xD0\xBB\xD0\xB0\xD1\x81\xD1\x81\xD0\xB8\xD0\xBA\xD0\xB0", "Classic Offline", "4",
        818.0f, 398.0f, 4,
        {
            {1,   0,   0, 174, 130, false}, {2, 178,   0, 640, 398, true},
            {3,   0, 134, 174, 130, false}, {4,   0, 268, 174, 130, false},
            {0,0,0,0,0,false}, {0,0,0,0,0,false}, {0,0,0,0,0,false},
            {0,0,0,0,0,false}, {0,0,0,0,0,false}
        }
    }
};

const IconDef kIcons[kMaxIcons] = {
    {"common://ico_64x_controller.png", "Gamepad", "gamepad"},
    {"common://ico_64x_games.png", "Games", "gamepad"},
    {"common://ico_64x_installedgame.png", "Disc", "disc"},
    {"common://ico_64x_gamedemo.png", "Demo", "star"},
    {"common://ico_64x_gameAddOn.png", "AddOn", "plus"},
    {"common://ico_64x_gamevideos.png", "Trailers", "video"},
    {"common://ico_64x_gond.png", "GoD", "disc"},
    {"common://ico_64x_JoinGame.png", "Join", "play"},
    {"common://ico_64x_rewards.png", "Rewards", "star"},
    {"common://ico_64x_Popular.png", "Popular", "star"},
    {"common://ico_64x_NewReleases.png", "New", "spark"},
    {"common://ico_64x_Marketplace.png", "Store", "bag"},
    {"common://ico_64x_Apps.png", "Apps", "grid"},
    {"common://ico_64x_Manage.png", "Tools", "wrench"},
    {"common://ico_64x_Search.png", "Search", "search"},
    {"common://ico_64x_overlay_bookmark.png", "Pin", "pin"},
    {"common://ico_64x_overlay_unbookmark.png", "Unpin", "pin"},
    {"common://ico_64x_overlay_notinterested.png", "Hide", "ban"},
    {"common://ico_64x_Gift.png", "Gift", "gift"},
    {"common://ico_64x_Calendar.png", "Calendar", "clock"},
    {"common://ico_64x_clock.png", "Recent", "clock"},
    {"common://ico_64x_Studios.png", "Studios", "star"},
    {"common://ico_64x_addEditText.png", "Editor", "edit"},
    {"common://ico_64x_Question.png", "Help", "help"},
    {"common://ico_64x_warning.png", "Warn", "alert"},
    {"common://ico_64x_AvatarMarketplace.png", "Avatar Shop", "bag"},
    {"common://ico_64x_CustomAvatar.png", "Avatar", "user"},
    {"common://ico_64x_console.png", "Console", "console"},
    {"common://ico_64x_Setting.png", "Settings", "gear"},
    {"common://ico_64x_SettingsPreferences.png", "Prefs", "sliders"},
    {"common://ico_64x_changeTheme.png", "Theme", "layout"},
    {"common://ico_64x_AllDevices.png", "Storage", "hdd"},
    {"common://ico_64x_BuiltInMU.png", "Memory", "hdd"},
    {"common://ico_64x_HD.png", "HD", "tv"},
    {"common://ico_64x_TurnOff.png", "Power", "power"},
    {"common://ico_64x_Back.png", "Back", "back"},
    {"common://ico_64x_cancel.png", "Cancel", "close"},
    {"common://ico_64x_family.png", "Family", "family"},
    {"common://ico_64x_parentalControl.png", "Shield", "shield"},
    {"common://ico_64x_privacy.png", "Privacy", "lock"},
    {"common://ico_64x_kinect_device.png", "Kinect", "sensor"},
    {"common://ico_64x_PC_white.png", "PC", "pc"},
    {"common://ico_64x_video.png", "Video", "video"},
    {"common://ico_64x_movie.png", "Movie", "video"},
    {"common://ico_64x_watch_movies.png", "Watch", "play"},
    {"common://ico_64x_TV.png", "TV", "tv"},
    {"common://ico_64x_mtv.png", "MTV", "tv"},
    {"common://ico_64x_SongFile.png", "Music", "music"},
    {"common://ico_64x_groove.png", "Groove", "music"},
    {"common://ico_64x_ZuneLogo.png", "Zune", "music"},
    {"common://ico_64x_pic.png", "Pictures", "image"},
    {"common://ico_64x_network.png", "Network", "wifi"},
    {"common://ico_64x_internet.png", "Internet", "globe"},
    {"common://ico_64x_globe.png", "Globe", "globe"},
    {"common://ico_64x_your_profile.png", "Profile", "user"},
    {"common://ico_64x_AccountManagement.png", "Account", "user"},
    {"common://ico_64x_SignIn.png", "SignIn", "user"},
    {"common://ico_64x_SkipSignIn.png", "Skip", "user"},
    {"common://ico_64x_ChangeGamertag.png", "Tag", "user"},
    {"common://ico_64x_AddFriends.png", "Friends", "family"},
    {"common://ico_64x_ActivityFeed.png", "Feed", "list"},
    {"common://ico_64x_Chat.png", "Chat", "chat"},
    {"common://ico_64x_Messages.png", "Mail", "chat"},
    {"common://ico_64x_StartParty.png", "Party", "family"},
    {"common://ico_64x_InviteParty.png", "Invite", "plus"},
    {"common://ico_64x_LeaveParty.png", "Leave", "back"},
    {"common://ico_64x_Beacon.png", "Beacon", "wifi"},
    {"common://Ico_64x_AZ.png", "A-Z", "list"},
};

const ActionPreset kActions[kMaxActions] = {
    {"disc",       "\xD0\x94\xD0\xB8\xD1\x81\xD0\xBA \xD0\xB2 \xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB5", "Disc in Tray", true, "slot://DiscInTray", "", "", "", "common://ico_64x_installedgame.png", "\xD0\x94\xD0\xB8\xD1\x81\xD0\xBA \xD0\xB2 \xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB5", "Disc in Tray", "DiscInTray", false},
    {"games",      "\xD0\x9C\xD0\xBE\xD0\xB8 \xD0\xB8\xD0\xB3\xD1\x80\xD1\x8B", "My Games", false, "", "EcNavToURI", "gameslibrary:_RootTitle=%slot_description%;", "", "common://ico_64x_controller.png", "\xD0\x9C\xD0\xBE\xD0\xB8 \xD0\xB8\xD0\xB3\xD1\x80\xD1\x8B", "My Games", "My Games", false},
    {"stockgames", "\xD0\xA1\xD0\xB8\xD1\x81\xD1\x82\xD0\xB5\xD0\xBC\xD0\xBD\xD0\xB0\xD1\x8F \xD0\xB1\xD0\xB8\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBE\xD1\x82\xD0\xB5\xD0\xBA\xD0\xB0 \xD0\xB8\xD0\xB3\xD1\x80", "Stock Games Library", false, "", "EcNavToURI", "gameslibrary:_RootTitle=%slot_description%;", "", "common://ico_64x_games.png", "\xD0\xA1\xD0\xB8\xD1\x81\xD1\x82\xD0\xB5\xD0\xBC\xD0\xBD\xD0\xB0\xD1\x8F \xD0\xB1\xD0\xB8\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBE\xD1\x82\xD0\xB5\xD0\xBA\xD0\xB0", "Stock Library", "StockGames", false},
    {"recent",     "\xD0\x9D\xD0\xB5\xD0\xB4\xD0\xB0\xD0\xB2\xD0\xBD\xD0\xB8\xD0\xB5", "Recent", false, "", "EcNavToURI", "contentlibrary:_SlotCount=10;SortOrder=2;_Launch=true;_Quickplay", "", "common://ico_64x_clock.png", "\xD0\x9D\xD0\xB5\xD0\xB4\xD0\xB0\xD0\xB2\xD0\xBD\xD0\xB8\xD0\xB5", "Recent", "Recent", false},
    {"apps",       "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Apps", false, "", "EcNavToURI", "applibrary:_LibraryType=apps;", "", "common://ico_64x_Apps.png", "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Apps", "Apps", false},
    {"store",    "\xD0\x9C\xD0\xB0\xD0\xB3\xD0\xB0\xD0\xB7\xD0\xB8\xD0\xBD Metro360", "Metro360 Store", false, "", "EcNavToLocalEpixManifest", "epix://metro360_store.xml", "", "common://ico_64x_Marketplace.png", "\xD0\x9C\xD0\xB0\xD0\xB3\xD0\xB0\xD0\xB7\xD0\xB8\xD0\xBD", "Store", "Store", false},
    {"layouts",  "\xD0\x9C\xD0\xB0\xD0\xBA\xD0\xB5\xD1\x82 \xD0\xB4\xD0\xB0\xD1\x88\xD0\xB1\xD0\xBE\xD1\x80\xD0\xB4\xD0\xB0", "Dashboard Layout", false, "", "EcNavToLocalEpixManifest", "epix://metro360_layouts.xml", "", "common://ico_64x_changeTheme.png", "\xD0\x9C\xD0\xB0\xD0\xBA\xD0\xB5\xD1\x82 \xD0\xB4\xD0\xB0\xD1\x88\xD0\xB1\xD0\xBE\xD1\x80\xD0\xB4\xD0\xB0", "Dashboard Layout", "Layouts", false},
    {"editor",   "\xD0\xA0\xD0\xB5\xD0\xB4\xD0\xB0\xD0\xBA\xD1\x82\xD0\xBE\xD1\x80 \xD0\xBC\xD0\xB0\xD0\xBA\xD0\xB5\xD1\x82\xD0\xB0", "Layout Editor", false, "", "EcLaunchLocalTitle", "hdd1:\\Plugins\\metro360\\editor\\MetroLayoutEditor.xex", "", "common://ico_64x_addEditText.png", "\xD0\xA0\xD0\xB5\xD0\xB4\xD0\xB0\xD0\xBA\xD1\x82\xD0\xBE\xD1\x80 \xD0\xBC\xD0\xB0\xD0\xBA\xD0\xB5\xD1\x82\xD0\xB0", "Layout Editor", "LayoutEditor", false},
    {"system",   "\xD0\xA1\xD0\xB8\xD1\x81\xD1\x82\xD0\xB5\xD0\xBC\xD0\xB0", "System", false, "", "EcNavToSettings", "", "", "common://ico_64x_console.png", "\xD0\xA1\xD0\xB8\xD1\x81\xD1\x82\xD0\xB5\xD0\xBC\xD0\xB0", "System", "System", true},
    {"storage",  "\xD0\xA5\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB8\xD0\xBB\xD0\xB8\xD1\x89\xD0\xB5", "Storage", false, "", "EcNavToSceneInApp", "Memory.xzp", "DeviceSelector.xur", "common://ico_64x_AllDevices.png", "\xD0\xA5\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB8\xD0\xBB\xD0\xB8\xD1\x89\xD0\xB5", "Storage", "Storage", true},
    {"network",  "\xD0\xA1\xD0\xB5\xD1\x82\xD1\x8C", "Network", false, "", "EcNavToSceneInApp", "Network.xzp", "NetworkMain.xur", "common://ico_64x_network.png", "\xD0\xA1\xD0\xB5\xD1\x82\xD1\x8C", "Network", "Network", true},
    {"profile",  "\xD0\x9F\xD1\x80\xD0\xBE\xD1\x84\xD0\xB8\xD0\xBB\xD1\x8C", "Profile", false, "", "EcShowGamerCard", "", "", "common://ico_64x_pic.png", "\xD0\x9F\xD1\x80\xD0\xBE\xD1\x84\xD0\xB8\xD0\xBB\xD1\x8C", "Profile", "Profile", true},
    {"prefs",    "\xD0\x9F\xD1\x80\xD0\xB5\xD0\xB4\xD0\xBF\xD0\xBE\xD1\x87\xD1\x82\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Preferences", false, "", "EcShowOptionsUI", "", "", "common://ico_64x_SettingsPreferences.png", "\xD0\x9F\xD1\x80\xD0\xB5\xD0\xB4\xD0\xBF\xD0\xBE\xD1\x87\xD1\x82\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Preferences", "Preferences", true},
    {"family",   "\xD0\xA1\xD0\xB5\xD0\xBC\xD0\xB5\xD0\xB9\xD0\xBD\xD1\x8B\xD0\xB5", "Family", false, "", "EcNavToFamilySettings", "", "", "common://ico_64x_family.png", "\xD0\xA1\xD0\xB5\xD0\xBC\xD0\xB5\xD0\xB9\xD0\xBD\xD1\x8B\xD0\xB5", "Family", "Family", true},
    {"video",    "\xD0\x92\xD0\xB8\xD0\xB4\xD0\xB5\xD0\xBE", "Video", false, "", "EcNavToVideoLibrary", "", "", "common://ico_64x_video.png", "\xD0\x92\xD0\xB8\xD0\xB4\xD0\xB5\xD0\xBE", "Video", "Video", false},
    {"music",    "\xD0\x9C\xD1\x83\xD0\xB7\xD1\x8B\xD0\xBA\xD0\xB0", "Music", false, "", "EcNavToMusicLibrary", "", "", "common://ico_64x_SongFile.png", "\xD0\x9C\xD1\x83\xD0\xB7\xD1\x8B\xD0\xBA\xD0\xB0", "Music", "Music", false},
    {"pictures", "\xD0\x98\xD0\xB7\xD0\xBE\xD0\xB1\xD1\x80\xD0\xB0\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Pictures", false, "", "EcNavToPictureLibrary", "", "", "common://ico_64x_pic.png", "\xD0\x98\xD0\xB7\xD0\xBE\xD0\xB1\xD1\x80\xD0\xB0\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Pictures", "Pictures", false},
    {"xex",      "\xD0\x97\xD0\xB0\xD0\xBF\xD1\x83\xD1\x81\xD0\xBA .xex", "Launch .xex", false, "", "EcLaunchLocalTitle", "hdd1:\\Utils\\Omni360.xex", "", "common://ico_64x_Manage.png", "Omni360", "Omni360", "LaunchXex", false},
    {"reload",   "\xD0\x9E\xD0\xB1\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB8\xD1\x82\xD1\x8C \xD0\xB4\xD0\xB0\xD1\x88", "Reload Dash", false, "", "EcLaunchLocalTitle", "@reload", "", "common://ico_64x_changeTheme.png", "\xD0\x9E\xD0\xB1\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB8\xD1\x82\xD1\x8C \xD0\xB4\xD0\xB0\xD1\x88", "Reload Dash", "ReloadDash", false},
    {"reboot",   "\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB7\xD0\xB0\xD0\xB3\xD1\x80\xD1\x83\xD0\xB7\xD0\xBA\xD0\xB0", "Reboot", false, "", "EcLaunchLocalTitle", "@reboot", "", "common://ico_64x_Setting.png", "\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB7\xD0\xB0\xD0\xB3\xD1\x80\xD1\x83\xD0\xB7\xD0\xBA\xD0\xB0", "Reboot", "Reboot", false},
    {"shutdown", "\xD0\x92\xD1\x8B\xD0\xBA\xD0\xBB\xD1\x8E\xD1\x87\xD0\xB8\xD1\x82\xD1\x8C", "Turn Off", false, "", "EcShutdownConsole", "", "", "common://ico_64x_TurnOff.png", "\xD0\x92\xD1\x8B\xD0\xBA\xD0\xBB\xD1\x8E\xD1\x87\xD0\xB8\xD1\x82\xD1\x8C", "Turn Off", "Turn Off", false},
    {"back",     "\xD0\x9D\xD0\xB0\xD0\xB7\xD0\xB0\xD0\xB4", "Back", false, "", "EcNavBack", "", "", "common://ico_64x_Back.png", "\xD0\x9D\xD0\xB0\xD0\xB7\xD0\xB0\xD0\xB4", "Back", "Back", false},
    {"custom",   "\xD0\xA1\xD0\xB2\xD0\xBE\xD1\x8F \xD0\xBA\xD0\xBE\xD0\xBC\xD0\xB0\xD0\xBD\xD0\xB4\xD0\xB0", "Custom Cmd", false, "", "EcNavToURI", "", "", "common://ico_64x_Question.png", "\xD0\x9F\xD0\xBB\xD0\xB8\xD1\x82\xD0\xBA\xD0\xB0", "Tile", "Custom", false},
};

static void CopyStr(char* dst, size_t cap, const char* src) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    _snprintf(dst, cap - 1, "%s", src);
    dst[cap - 1] = '\0';
}

static void TrimInPlace(char* s) {
    if (!s) return;
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' || s[len - 1] == '\n'))
        s[--len] = '\0';
    char* p = s;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static void XmlUnescape(char* s) {
    char* r = s;
    char* w = s;
    while (*r) {
        if (*r == '&') {
            if (strncmp(r, "&amp;", 5) == 0)  { *w++ = '&';  r += 5; continue; }
            if (strncmp(r, "&lt;", 4) == 0)   { *w++ = '<';  r += 4; continue; }
            if (strncmp(r, "&gt;", 4) == 0)   { *w++ = '>';  r += 4; continue; }
            if (strncmp(r, "&quot;", 6) == 0) { *w++ = '"';  r += 6; continue; }
            if (strncmp(r, "&apos;", 6) == 0) { *w++ = '\''; r += 6; continue; }
        }
        *w++ = *r++;
    }
    *w = '\0';
}

static bool ExtractTag(const char* begin, const char* end, const char* tag, char* out, size_t cap) {
    char open_tag[64];
    char close_tag[64];
    _snprintf(open_tag, sizeof(open_tag) - 1, "<%s", tag);
    open_tag[sizeof(open_tag) - 1] = '\0';
    _snprintf(close_tag, sizeof(close_tag) - 1, "</%s>", tag);
    close_tag[sizeof(close_tag) - 1] = '\0';

    const size_t olen = strlen(open_tag);
    const char* p = begin;
    while (p < end) {
        const char* found = strstr(p, open_tag);
        if (!found || found >= end) return false;
        char next = found[olen];
        if (next != '>' && next != ' ' && next != '\t' && next != '\r' && next != '\n') {
            p = found + olen;
            continue;
        }
        const char* gt = strchr(found, '>');
        if (!gt || gt >= end) return false;
        if (gt > found && gt[-1] == '/') {
            out[0] = '\0';
            return true;
        }
        const char* c = strstr(gt + 1, close_tag);
        if (!c || c >= end) return false;
        size_t len = static_cast<size_t>(c - (gt + 1));
        if (len >= cap) len = cap - 1;
        memcpy(out, gt + 1, len);
        out[len] = '\0';
        TrimInPlace(out);
        XmlUnescape(out);
        return true;
    }
    return false;
}

static bool AppendStr(char* buf, size_t cap, size_t* pos, const char* s) {
    size_t slen = strlen(s);
    if (*pos + slen + 1 >= cap) return false;
    memcpy(buf + *pos, s, slen);
    *pos += slen;
    buf[*pos] = '\0';
    return true;
}

static bool AppendXmlEscaped(char* buf, size_t cap, size_t* pos, const char* s) {
    for (const char* p = s; *p; ++p) {
        const char* rep = NULL;
        switch (*p) {
            case '&': rep = "&amp;"; break;
            case '<': rep = "&lt;"; break;
            case '>': rep = "&gt;"; break;
            case '"': rep = "&quot;"; break;
            case '\'': rep = "&apos;"; break;
            default: break;
        }
        if (rep) {
            if (!AppendStr(buf, cap, pos, rep)) return false;
        } else {
            if (*pos + 2 >= cap) return false;
            buf[(*pos)++] = *p;
            buf[*pos] = '\0';
        }
    }
    return true;
}

struct JpgBuf {
    unsigned char* data;
    size_t         len;
    size_t         cap;
};

static void JpgWriteCallback(void* ctx, void* data, int size) {
    JpgBuf* jb = static_cast<JpgBuf*>(ctx);
    if (!jb || size <= 0) return;
    if (jb->len + static_cast<size_t>(size) > jb->cap) {
        size_t new_cap = jb->cap * 2 + static_cast<size_t>(size);
        unsigned char* nb = static_cast<unsigned char*>(realloc(jb->data, new_cap));
        if (!nb) return;
        jb->data = nb;
        jb->cap = new_cap;
    }
    memcpy(jb->data + jb->len, data, static_cast<size_t>(size));
    jb->len += static_cast<size_t>(size);
}

static void FillRectRGB(unsigned char* img, int w, int h, int x0, int y0, int x1, int y1,
                        unsigned char r, unsigned char g, unsigned char b) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    for (int y = y0; y < y1; ++y) {
        unsigned char* row = img + (y * w + x0) * 3;
        for (int x = x0; x < x1; ++x) {
            row[0] = r; row[1] = g; row[2] = b;
            row += 3;
        }
    }
}

static void FillCircleRGB(unsigned char* img, int w, int h, int cx, int cy, int rad,
                          unsigned char r, unsigned char g, unsigned char b) {
    int r2 = rad * rad;
    for (int dy = -rad; dy <= rad; ++dy) {
        int y = cy + dy;
        if (y < 0 || y >= h) continue;
        for (int dx = -rad; dx <= rad; ++dx) {
            if (dx * dx + dy * dy > r2) continue;
            int x = cx + dx;
            if (x < 0 || x >= w) continue;
            unsigned char* p = img + (y * w + x) * 3;
            p[0] = r; p[1] = g; p[2] = b;
        }
    }
}

static void DrawMiniGlyphRGB(unsigned char* img, int w, int h, const char* glyph, int cx, int cy, int r) {
    if (strcmp(glyph, "disc") == 0) {
        FillCircleRGB(img, w, h, cx, cy, r, 248, 252, 248);
        FillCircleRGB(img, w, h, cx, cy, r / 3 + 1, 16, 124, 16);
    } else if (strcmp(glyph, "gamepad") == 0) {
        FillRectRGB(img, w, h, cx - r, cy - r / 2, cx + r, cy + r / 2, 248, 252, 248);
        FillCircleRGB(img, w, h, cx - r / 2, cy, r / 5 + 1, 16, 124, 16);
        FillCircleRGB(img, w, h, cx + r / 2, cy - r / 6, r / 5 + 1, 16, 124, 16);
    } else if (strcmp(glyph, "grid") == 0) {
        int g = (r / 4 > 1) ? (r / 4) : 2;
        int sz = r - g / 2;
        FillRectRGB(img, w, h, cx - r, cy - r, cx - r + sz, cy - r + sz, 248, 252, 248);
        FillRectRGB(img, w, h, cx + g / 2, cy - r, cx + r, cy - r + sz, 248, 252, 248);
        FillRectRGB(img, w, h, cx - r, cy + g / 2, cx - r + sz, cy + r, 248, 252, 248);
        FillRectRGB(img, w, h, cx + g / 2, cy + g / 2, cx + r, cy + r, 248, 252, 248);
    } else if (strcmp(glyph, "console") == 0) {
        FillRectRGB(img, w, h, cx - r / 2, cy - r, cx + r / 2, cy + r, 248, 252, 248);
        FillCircleRGB(img, w, h, cx, cy - r / 5, r / 5 + 1, 16, 124, 16);
    } else {
        FillRectRGB(img, w, h, cx - r * 3 / 4, cy - r * 3 / 4, cx + r * 3 / 4, cy + r * 3 / 4, 248, 252, 248);
        FillCircleRGB(img, w, h, cx, cy, r / 4, 16, 124, 16);
    }
}

static void ScanDirXex(const char* dir_path, int depth, XexEntry* out_list, int* count, int max_count) {
    if (depth > 2 || *count >= max_count) return;
    char pattern[200];
    _snprintf(pattern, sizeof(pattern) - 1, "%s\\*", dir_path);
    pattern[sizeof(pattern) - 1] = '\0';

    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        char full[220];
        _snprintf(full, sizeof(full) - 1, "%s\\%s", dir_path, fd.cFileName);
        full[sizeof(full) - 1] = '\0';
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ScanDirXex(full, depth + 1, out_list, count, max_count);
        } else {
            size_t len = strlen(fd.cFileName);
            if (len > 4 && _stricmp(fd.cFileName + len - 4, ".xex") == 0 && *count < max_count) {
                CopyStr(out_list[*count].path, sizeof(out_list[*count].path), full);
                // Use parent folder name if filename is default.xex
                if (_stricmp(fd.cFileName, "default.xex") == 0) {
                    const char* sl = strrchr(dir_path, '\\');
                    CopyStr(out_list[*count].label, sizeof(out_list[*count].label), sl ? (sl + 1) : fd.cFileName);
                } else {
                    CopyStr(out_list[*count].label, sizeof(out_list[*count].label), fd.cFileName);
                }
                (*count)++;
            }
        }
    } while (FindNextFileA(h, &fd) && *count < max_count);
    FindClose(h);
}

}  // namespace

bool IsConsoleRussian() {
    static int cached = -1;
    if (cached < 0) {
        cached = (XGetLanguage() == XC_LANGUAGE_RUSSIAN) ? 1 : 0;
    }
    return cached != 0;
}

const char* LocStr(const char* ru, const char* en) {
    return IsConsoleRussian() ? ru : en;
}

const TemplateDef* GetTemplates(int* out_count) {
    if (out_count) *out_count = kMaxTemplates;
    return kTemplates;
}

const TemplateDef* FindTemplate(const char* uri_or_key) {
    if (!uri_or_key) return &kTemplates[0];
    char clean[64];
    CopyStr(clean, sizeof(clean), uri_or_key);
    _strlwr(clean);
    const char* p = clean;
    if (strncmp(p, "epix://", 7) == 0) p += 7;
    char key[64];
    CopyStr(key, sizeof(key), p);
    size_t len = strlen(key);
    if (len > 4 && strcmp(key + len - 4, ".xur") == 0) key[len - 4] = '\0';
    for (int i = 0; i < kMaxTemplates; ++i) {
        if (strcmp(kTemplates[i].key, key) == 0) return &kTemplates[i];
    }
    return &kTemplates[0];
}

const IconDef* GetIcons(int* out_count) {
    if (out_count) *out_count = kMaxIcons;
    return kIcons;
}

const char* GlyphForSlot(const DashSlot* slot) {
    if (!slot) return "grid";
    if (strstr(slot->definition_path, "DiscInTray") != NULL) return "disc";
    for (int i = 0; i < kMaxIcons; ++i) {
        if (_stricmp(kIcons[i].path, slot->icon) == 0) return kIcons[i].glyph;
    }
    return "grid";
}

const ActionPreset* GetActions(int* out_count) {
    if (out_count) *out_count = kMaxActions;
    return kActions;
}

const char* ResolveDisplayText(const char* raw) {
    if (!raw || !raw[0]) return "";
    if (_stricmp(raw, "%EvResStr(IDS_CHANNEL_HOME_VUI_DISPLAY)%") == 0) return LocStr("\xD0\xB4\xD0\xBE\xD0\xBC\xD0\xB0\xD1\x88\xD0\xBD\xD1\x8F\xD1\x8F", "home");
    if (_stricmp(raw, "%EvResStr(IDS_CHANNEL_GAMES_VUI_DISPLAY)%") == 0) return LocStr("\xD0\xB8\xD0\xB3\xD1\x80\xD1\x8B", "games");
    if (_stricmp(raw, "%EvResStr(IDS_CHANNEL_APPS_VUI_DISPLAY)%") == 0) return LocStr("\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "apps");
    if (_stricmp(raw, "%EvResStr(IDS_CHANNEL_SETTINGS_VUI_DISPLAY)%") == 0) return LocStr("\xD0\xBD\xD0\xB0\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB9\xD0\xBA\xD0\xB8", "settings");
    if (_stricmp(raw, "%EvResStr(IDS_SLOT_GAMES_COLLECTION_VUI_DISPLAY)%") == 0) return LocStr("\xD0\x9C\xD0\xBE\xD0\xB8 \xD0\xB8\xD0\xB3\xD1\x80\xD1\x8B", "My Games");
    if (_stricmp(raw, "%EvResStr(IDS_SLOT_APPS_COLLECTION_VUI_DISPLAY)%") == 0) return LocStr("\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Apps");
    if (_stricmp(raw, "%EvResStr(IDS_SLOT_QUICKPLAY_VUI_DISPLAY)%") == 0) return LocStr("\xD0\x9D\xD0\xB5\xD0\xB4\xD0\xB0\xD0\xB2\xD0\xBD\xD0\xB8\xD0\xB5", "Recent");
    if (_stricmp(raw, "%EvResStr(IDS_SLOT_SETTINGS_SYSTEM_VUI_DISPLAY)%") == 0) return LocStr("\xD0\xA1\xD0\xB8\xD1\x81\xD1\x82\xD0\xB5\xD0\xBC\xD0\xB0", "System");
    if (_stricmp(raw, "%EvResStr(IDS_SLOT_SETTINGS_PROFILE_VUI_DISPLAY)%") == 0) return LocStr("\xD0\x9F\xD1\x80\xD0\xBE\xD1\x84\xD0\xB8\xD0\xBB\xD1\x8C", "Profile");
    if (_stricmp(raw, "%EvResStr(IDS_SLOT_SETTINGS_PREFERENCES_VUI_DISPLAY)%") == 0) return LocStr("\xD0\x9F\xD1\x80\xD0\xB5\xD0\xB4\xD0\xBF\xD0\xBE\xD1\x87\xD1\x82\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F", "Preferences");
    if (_strnicmp(raw, "%EvResStr(IDS_SLOT_SETTINGS_FAMILY_VUI_DISPLAY)", 45) == 0) return LocStr("\xD0\xA1\xD0\xB5\xD0\xBC\xD0\xB5\xD0\xB9\xD0\xBD\xD1\x8B\xD0\xB5", "Family");
    if (_stricmp(raw, "%EvResStr(IDS_SLOT_SETTINGS_TURNOFF_VUI_DISPLAY)%") == 0) return LocStr("\xD0\x92\xD1\x8B\xD0\xBA\xD0\xBB\xD1\x8E\xD1\x87\xD0\xB8\xD1\x82\xD1\x8C", "Turn Off");
    return raw;
}

void InitDefaultSlot(DashSlot* slot, const ActionPreset* action) {
    memset(slot, 0, sizeof(*slot));
    slot->enabled = true;
    if (!action) return;
    CopyStr(slot->name, sizeof(slot->name), action->default_name);
    CopyStr(slot->description, sizeof(slot->description), LocStr(action->default_desc, action->default_desc_en));
    CopyStr(slot->icon, sizeof(slot->icon), action->icon);
    CopyStr(slot->definition_path, sizeof(slot->definition_path), action->definition_path);
    CopyStr(slot->cmd, sizeof(slot->cmd), action->cmd);
    CopyStr(slot->param, sizeof(slot->param), action->param);
    CopyStr(slot->param2, sizeof(slot->param2), action->param2);
    slot->controller_required = action->controller_required;
}

void InitDefaultManifest(DashManifest* m, const char* home_template) {
    memset(m, 0, sizeof(*m));
    CopyStr(m->id, sizeof(m->id), "nuihub");
    CopyStr(m->default_channel_id, sizeof(m->default_channel_id), "HOME");
    m->channel_count = 5;

    CopyStr(m->channels[0].id, sizeof(m->channels[0].id), "HOME");
    CopyStr(m->channels[0].description, sizeof(m->channels[0].description), "\xD0\xB4\xD0\xBE\xD0\xBC\xD0\xB0\xD1\x88\xD0\xBD\xD1\x8F\xD1\x8F");
    CopyStr(m->channels[0].template_uri, sizeof(m->channels[0].template_uri), home_template ? home_template : "epix://template6hd.xur");
    m->channels[0].slot_count = 6;
    InitDefaultSlot(&m->channels[0].slots[0], &kActions[0]);
    InitDefaultSlot(&m->channels[0].slots[1], &kActions[1]);
    InitDefaultSlot(&m->channels[0].slots[2], &kActions[2]);
    InitDefaultSlot(&m->channels[0].slots[3], &kActions[4]);
    InitDefaultSlot(&m->channels[0].slots[4], &kActions[3]);
    InitDefaultSlot(&m->channels[0].slots[5], &kActions[6]);

    CopyStr(m->channels[1].id, sizeof(m->channels[1].id), "social");
    CopyStr(m->channels[1].description, sizeof(m->channels[1].description), "social");
    CopyStr(m->channels[1].definition_path, sizeof(m->channels[1].definition_path), "channel://BuiltIn.Social.Lua.Offline.xzp");

    CopyStr(m->channels[2].id, sizeof(m->channels[2].id), "GAMES");
    CopyStr(m->channels[2].description, sizeof(m->channels[2].description), "\xD0\xB8\xD0\xB3\xD1\x80\xD1\x8B");
    CopyStr(m->channels[2].template_uri, sizeof(m->channels[2].template_uri), "epix://template6hd.xur");
    CopyStr(m->channels[2].vui_context, sizeof(m->channels[2].vui_context), "game");
    m->channels[2].slot_count = 3;
    InitDefaultSlot(&m->channels[2].slots[0], &kActions[1]);
    InitDefaultSlot(&m->channels[2].slots[1], &kActions[2]);
    InitDefaultSlot(&m->channels[2].slots[2], &kActions[0]);

    CopyStr(m->channels[3].id, sizeof(m->channels[3].id), "APPS");
    CopyStr(m->channels[3].description, sizeof(m->channels[3].description), "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBE\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD1\x8F");
    CopyStr(m->channels[3].template_uri, sizeof(m->channels[3].template_uri), "epix://template6hd.xur");
    m->channels[3].slot_count = 4;
    InitDefaultSlot(&m->channels[3].slots[0], &kActions[3]);
    InitDefaultSlot(&m->channels[3].slots[1], &kActions[13]);
    InitDefaultSlot(&m->channels[3].slots[2], &kActions[14]);
    InitDefaultSlot(&m->channels[3].slots[3], &kActions[15]);

    CopyStr(m->channels[4].id, sizeof(m->channels[4].id), "SETTINGS");
    CopyStr(m->channels[4].description, sizeof(m->channels[4].description), "\xD0\xBD\xD0\xB0\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xB9\xD0\xBA\xD0\xB8");
    CopyStr(m->channels[4].template_uri, sizeof(m->channels[4].template_uri), "epix://template6hd.xur");
    m->channels[4].slot_count = 6;
    InitDefaultSlot(&m->channels[4].slots[0], &kActions[7]);
    InitDefaultSlot(&m->channels[4].slots[1], &kActions[5]);
    InitDefaultSlot(&m->channels[4].slots[2], &kActions[6]);
    InitDefaultSlot(&m->channels[4].slots[3], &kActions[8]);
    InitDefaultSlot(&m->channels[4].slots[4], &kActions[9]);
    InitDefaultSlot(&m->channels[4].slots[5], &kActions[19]);
}

bool LoadFileToBuffer(const char* path, char** out_buf, DWORD* out_size) {
    *out_buf = NULL;
    if (out_size) *out_size = 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD sz = GetFileSize(h, NULL);
    if (sz == 0 || sz == static_cast<DWORD>(-1) || sz > 512 * 1024) {
        CloseHandle(h);
        return false;
    }
    char* buf = static_cast<char*>(malloc(sz + 1));
    if (!buf) { CloseHandle(h); return false; }
    DWORD got = 0;
    bool ok = ReadFile(h, buf, sz, &got, NULL) && got == sz;
    CloseHandle(h);
    if (!ok) { free(buf); return false; }
    buf[sz] = '\0';
    *out_buf = buf;
    if (out_size) *out_size = sz;
    return true;
}

bool WriteFileAtomic(const char* path, const void* data, DWORD size) {
    char tmp[200];
    _snprintf(tmp, sizeof(tmp) - 1, "%s.tmp", path);
    tmp[sizeof(tmp) - 1] = '\0';

    HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    bool ok = WriteFile(h, data, size, &wrote, NULL) && wrote == size;
    if (ok) FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) { DeleteFileA(tmp); return false; }
    DeleteFileA(path);
    if (!MoveFileA(tmp, path)) { DeleteFileA(tmp); return false; }
    return true;
}

bool ParseDashHomeXml(const char* xml, DashManifest* out) {
    if (!xml || !out) return false;
    memset(out, 0, sizeof(*out));
    CopyStr(out->id, sizeof(out->id), "nuihub");
    CopyStr(out->default_channel_id, sizeof(out->default_channel_id), "HOME");

    const char* doc_end = xml + strlen(xml);
    const char* first_ch = strstr(xml, "<channel");
    if (!first_ch) return false;

    ExtractTag(xml, first_ch, "id", out->id, sizeof(out->id));
    ExtractTag(xml, first_ch, "defaultchannelid", out->default_channel_id, sizeof(out->default_channel_id));

    const char* p = first_ch;
    while (p < doc_end && out->channel_count < kMaxChannels) {
        const char* ch_start = strstr(p, "<channel>");
        if (!ch_start) break;
        const char* ch_end = strstr(ch_start, "</channel>");
        if (!ch_end) break;

        DashChannel* ch = &out->channels[out->channel_count];
        memset(ch, 0, sizeof(*ch));
        ExtractTag(ch_start, ch_end, "id", ch->id, sizeof(ch->id));
        if (!ch->id[0]) CopyStr(ch->id, sizeof(ch->id), "TAB");

        const char* cdef = strstr(ch_start, "<channeldef");
        if (cdef && cdef < ch_end) {
            const char* cdef_gt = strchr(cdef, '>');
            const char* lt_attr = strstr(cdef, "layouttemplate=\"");
            if (lt_attr && cdef_gt && lt_attr < cdef_gt) {
                const char* v0 = lt_attr + 16;
                const char* v1 = strchr(v0, '"');
                if (v1 && v1 < cdef_gt) {
                    size_t ln = static_cast<size_t>(v1 - v0);
                    if (ln >= sizeof(ch->template_uri)) ln = sizeof(ch->template_uri) - 1;
                    memcpy(ch->template_uri, v0, ln);
                    ch->template_uri[ln] = '\0';
                }
            }
            if (!ch->template_uri[0]) CopyStr(ch->template_uri, sizeof(ch->template_uri), "epix://template6hd.xur");

            // Channel description sits before first <slotgroup>
            const char* first_sg = strstr(cdef, "<slotgroup>");
            const char* desc_end = (first_sg && first_sg < ch_end) ? first_sg : ch_end;
            ExtractTag(cdef, desc_end, "description", ch->description, sizeof(ch->description));
            if (!ch->description[0]) CopyStr(ch->description, sizeof(ch->description), ch->id);
            CopyStr(ch->description, sizeof(ch->description), ResolveDisplayText(ch->description));

            // Slots
            const char* sp = cdef;
            while (sp < ch_end && ch->slot_count < kMaxSlots) {
                const char* sg0 = strstr(sp, "<slotgroup>");
                if (!sg0 || sg0 >= ch_end) break;
                const char* sg1 = strstr(sg0, "</slotgroup>");
                if (!sg1 || sg1 >= ch_end) break;

                const char* sl0 = strstr(sg0, "<slot");
                const char* sl1 = sl0 ? strstr(sl0, "</slot>") : NULL;
                if (sl0 && sl1 && sl1 < sg1) {
                    DashSlot* sl = &ch->slots[ch->slot_count];
                    memset(sl, 0, sizeof(*sl));
                    sl->enabled = true;

                    const char* sl_gt = strchr(sl0, '>');
                    if (sl_gt && sl_gt < sl1) {
                        if (strstr(sl0, "showcontrollerrequired=\"Yes\"") && strstr(sl0, "showcontrollerrequired=\"Yes\"") < sl_gt)
                            sl->controller_required = true;
                    }

                    ExtractTag(sl0, sl1, "definitionpath", sl->definition_path, sizeof(sl->definition_path));
                    if (sl->definition_path[0]) {
                        CopyStr(sl->name, sizeof(sl->name), "DiscInTray");
                        CopyStr(sl->description, sizeof(sl->description), "\xD0\x94\xD0\xB8\xD1\x81\xD0\xBA \xD0\xB2 \xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB5");
                        CopyStr(sl->icon, sizeof(sl->icon), "common://ico_64x_installedgame.png");
                    } else {
                        ExtractTag(sl0, sl1, "name", sl->name, sizeof(sl->name));
                        ExtractTag(sl0, sl1, "description", sl->description, sizeof(sl->description));
                        CopyStr(sl->description, sizeof(sl->description), ResolveDisplayText(sl->description[0] ? sl->description : sl->name));
                        ExtractTag(sl0, sl1, "shallowimg", sl->shallow_img, sizeof(sl->shallow_img));

                        const char* da0 = strstr(sl0, "<deepasset>");
                        const char* da1 = da0 ? strstr(da0, "</deepasset>") : NULL;
                        if (da0 && da1 && da1 < sl1) {
                            ExtractTag(da0, da1, "param", sl->icon, sizeof(sl->icon));
                        }

                        const char* oc0 = strstr(sl0, "<onclick>");
                        const char* oc1 = oc0 ? strstr(oc0, "</onclick>") : NULL;
                        if (oc0 && oc1 && oc1 < sl1) {
                            ExtractTag(oc0, oc1, "cmd", sl->cmd, sizeof(sl->cmd));
                            ExtractTag(oc0, oc1, "param", sl->param, sizeof(sl->param));
                            ExtractTag(oc0, oc1, "param2", sl->param2, sizeof(sl->param2));
                        }

                        const char* md0 = strstr(sl0, "<metadata>");
                        const char* md1 = md0 ? strstr(md0, "</metadata>") : NULL;
                        if (md0 && md1 && md1 < sl1) {
                            char val[16];
                            if (ExtractTag(md0, md1, "value", val, sizeof(val)) && _stricmp(val, "no") == 0)
                                sl->enabled = false;
                        }
                    }
                    ch->slot_count++;
                }
                sp = sg1 + 12;
            }
            out->channel_count++;
        } else {
            if (ExtractTag(ch_start, ch_end, "definitionpath", ch->definition_path, sizeof(ch->definition_path)) &&
                ch->definition_path[0]) {
                CopyStr(ch->description, sizeof(ch->description), ch->id);
                out->channel_count++;
            }
        }
        p = ch_end + 10;
    }

    return out->channel_count > 0;
}

bool BuildDashHomeXml(const DashManifest* m, char* buf, size_t cap, DWORD* out_len) {
    if (!m || !buf || cap < 1024) return false;
    size_t pos = 0;
    buf[0] = '\0';
    if (!AppendStr(buf, cap, &pos, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<manifest>\n    <id>")) return false;
    if (!AppendXmlEscaped(buf, cap, &pos, m->id[0] ? m->id : "nuihub")) return false;
    if (!AppendStr(buf, cap, &pos, "</id>\n    <defaultchannelid>")) return false;
    const char* def_ch = m->default_channel_id[0] ? m->default_channel_id : (m->channel_count > 0 ? m->channels[0].id : "HOME");
    if (!AppendXmlEscaped(buf, cap, &pos, def_ch)) return false;
    if (!AppendStr(buf, cap, &pos, "</defaultchannelid>\n")) return false;

    for (int ci = 0; ci < m->channel_count; ++ci) {
        const DashChannel* ch = &m->channels[ci];
        if (!AppendStr(buf, cap, &pos, "\n    <channel>\n        <id>")) return false;
        if (!AppendXmlEscaped(buf, cap, &pos, ch->id[0] ? ch->id : "TAB")) return false;
        if (!AppendStr(buf, cap, &pos, "</id>\n")) return false;

        if (ch->definition_path[0]) {
            if (!AppendStr(buf, cap, &pos, "        <definitionpath>")) return false;
            if (!AppendXmlEscaped(buf, cap, &pos, ch->definition_path)) return false;
            if (!AppendStr(buf, cap, &pos, "</definitionpath>\n    </channel>\n")) return false;
            continue;
        }

        const TemplateDef* tpl = FindTemplate(ch->template_uri);

        if (ch->vui_context[0]) {
            if (!AppendStr(buf, cap, &pos, "        <metadata><property><name>VuiContext</name><value>")) return false;
            if (!AppendXmlEscaped(buf, cap, &pos, ch->vui_context)) return false;
            if (!AppendStr(buf, cap, &pos, "</value></property></metadata>\n")) return false;
        }
        if (!AppendStr(buf, cap, &pos, "        <channeldef layouttemplate=\"")) return false;
        if (!AppendXmlEscaped(buf, cap, &pos, tpl->uri)) return false;
        if (!AppendStr(buf, cap, &pos, "\">\n            <description>")) return false;
        if (!AppendXmlEscaped(buf, cap, &pos, ch->description[0] ? ch->description : ch->id)) return false;
        if (!AppendStr(buf, cap, &pos, "</description>\n")) return false;

        int max_s = (ch->slot_count < tpl->slot_count) ? ch->slot_count : tpl->slot_count;
        char used_names[kMaxSlots][72];
        int used_cnt = 0;
        for (int si = 0; si < max_s; ++si) {
            const DashSlot* sl = &ch->slots[si];
            if (!AppendStr(buf, cap, &pos, "            <slotgroup>\n")) return false;
            if (sl->definition_path[0]) {
                if (!AppendStr(buf, cap, &pos, "                <slot><definitionpath>")) return false;
                if (!AppendXmlEscaped(buf, cap, &pos, sl->definition_path)) return false;
                if (!AppendStr(buf, cap, &pos, "</definitionpath></slot>\n")) return false;
            } else {
                const char* base_name = sl->name[0] ? sl->name : "Tile";
                char uniq_name[72];
                CopyStr(uniq_name, sizeof(uniq_name), base_name);
                int dup = 2;
                for (;;) {
                    bool found_dup = false;
                    for (int ui = 0; ui < used_cnt; ++ui) {
                        if (_stricmp(used_names[ui], uniq_name) == 0) {
                            found_dup = true;
                            break;
                        }
                    }
                    if (!found_dup) break;
                    _snprintf(uniq_name, sizeof(uniq_name) - 1, "%s_%d", base_name, dup++);
                    uniq_name[sizeof(uniq_name) - 1] = '\0';
                }
                if (used_cnt < kMaxSlots) {
                    CopyStr(used_names[used_cnt++], sizeof(used_names[0]), uniq_name);
                }

                if (!AppendStr(buf, cap, &pos, sl->controller_required ? "                <slot showcontrollerrequired=\"Yes\">\n" : "                <slot>\n")) return false;
                if (!AppendStr(buf, cap, &pos, "                    <name>")) return false;
                if (!AppendXmlEscaped(buf, cap, &pos, uniq_name)) return false;
                if (!AppendStr(buf, cap, &pos, "</name>\n                    <description>")) return false;
                if (!AppendXmlEscaped(buf, cap, &pos, sl->description[0] ? sl->description : base_name)) return false;
                if (!AppendStr(buf, cap, &pos, "</description>\n")) return false;
                if (!sl->enabled) {
                    if (!AppendStr(buf, cap, &pos, "                    <metadata><property><name>enabled</name><value>no</value></property></metadata>\n")) return false;
                }
                if (sl->shallow_img[0]) {
                    if (!AppendStr(buf, cap, &pos, "                    <shallowimg>")) return false;
                    if (!AppendXmlEscaped(buf, cap, &pos, sl->shallow_img)) return false;
                    if (!AppendStr(buf, cap, &pos, "</shallowimg>\n")) return false;
                } else if (sl->icon[0]) {
                    if (!AppendStr(buf, cap, &pos, "                    <deepasset><format>EpixScene</format><path>EsLiveTile</path><param>")) return false;
                    if (!AppendXmlEscaped(buf, cap, &pos, sl->icon)) return false;
                    if (!AppendStr(buf, cap, &pos, "</param></deepasset>\n")) return false;
                }
                if (sl->cmd[0] && sl->enabled) {
                    if (!AppendStr(buf, cap, &pos, "                    <onclick><button>A</button><action>EpixCmd</action><cmd>")) return false;
                    if (!AppendXmlEscaped(buf, cap, &pos, sl->cmd)) return false;
                    if (!AppendStr(buf, cap, &pos, "</cmd>")) return false;
                    if (sl->param[0]) {
                        if (!AppendStr(buf, cap, &pos, "<param>")) return false;
                        if (!AppendXmlEscaped(buf, cap, &pos, sl->param)) return false;
                        if (!AppendStr(buf, cap, &pos, "</param>")) return false;
                    }
                    if (sl->param2[0]) {
                        if (!AppendStr(buf, cap, &pos, "<param2>")) return false;
                        if (!AppendXmlEscaped(buf, cap, &pos, sl->param2)) return false;
                        if (!AppendStr(buf, cap, &pos, "</param2>")) return false;
                    }
                    if (!AppendStr(buf, cap, &pos, "</onclick>\n")) return false;
                }
                if (!AppendStr(buf, cap, &pos, "                </slot>\n")) return false;
            }
            if (!AppendStr(buf, cap, &pos, "            </slotgroup>\n")) return false;
        }
        if (!AppendStr(buf, cap, &pos, "        </channeldef>\n    </channel>\n")) return false;
    }
    if (!AppendStr(buf, cap, &pos, "</manifest>\n")) return false;
    if (out_len) *out_len = static_cast<DWORD>(pos);
    return true;
}

bool RebuildLayoutsManifest(const PresetInfo* presets, int preset_count) {
    DashManifest lm;
    memset(&lm, 0, sizeof(lm));
    CopyStr(lm.id, sizeof(lm.id), "metro360layouts");
    CopyStr(lm.default_channel_id, sizeof(lm.default_channel_id), "LAYOUTS");

    int page_cap = 6; // Slot 1: Back, Slot 2: Editor, Slots 3..8: presets
    int idx = 0;
    while (lm.channel_count < kMaxChannels && (idx < preset_count || lm.channel_count == 0)) {
        DashChannel* ch = &lm.channels[lm.channel_count];
        if (lm.channel_count == 0) {
            CopyStr(ch->id, sizeof(ch->id), "LAYOUTS");
            CopyStr(ch->description, sizeof(ch->description), "\xD0\x9C\xD0\xB0\xD0\xBA\xD0\xB5\xD1\x82\xD1\x8B");
        } else {
            _snprintf(ch->id, sizeof(ch->id) - 1, "LAYOUTS_%d", lm.channel_count + 1);
            _snprintf(ch->description, sizeof(ch->description) - 1, "\xD0\x9C\xD0\xB0\xD0\xBA\xD0\xB5\xD1\x82\xD1\x8B %d", lm.channel_count + 1);
        }
        CopyStr(ch->template_uri, sizeof(ch->template_uri), "epix://template6hd.xur");
        InitDefaultSlot(&ch->slots[ch->slot_count++], &kActions[20]); // Back
        InitDefaultSlot(&ch->slots[ch->slot_count++], &kActions[6]);  // Layout Editor

        int added = 0;
        while (idx < preset_count && added < page_cap && ch->slot_count < 8) {
            DashSlot* sl = &ch->slots[ch->slot_count++];
            memset(sl, 0, sizeof(*sl));
            sl->enabled = true;
            CopyStr(sl->name, sizeof(sl->name), presets[idx].id);
            CopyStr(sl->description, sizeof(sl->description), presets[idx].title);
            _snprintf(sl->shallow_img, sizeof(sl->shallow_img) - 1, "epix://metro360_previews/%s", presets[idx].preview);
            CopyStr(sl->cmd, sizeof(sl->cmd), "EcLaunchLocalTitle");
            _snprintf(sl->param, sizeof(sl->param) - 1, "@layout:%s", presets[idx].file);
            idx++;
            added++;
        }
        lm.channel_count++;
    }

    char* buf = static_cast<char*>(malloc(65536));
    if (!buf) return false;
    DWORD len = 0;
    bool ok = BuildDashHomeXml(&lm, buf, 65536, &len) && WriteFileAtomic("metro360:\\layouts.xml", buf, len);
    free(buf);
    if (ok) {
        // Also write English layouts_en.xml for automatic language switching
        DashManifest lme = lm;
        for (int ci = 0; ci < lme.channel_count; ++ci) {
            _snprintf(lme.channels[ci].description, sizeof(lme.channels[ci].description) - 1,
                      ci == 0 ? "Layouts" : "Layouts %d", ci + 1);
            for (int si = 0; si < lme.channels[ci].slot_count; ++si) {
                DashSlot* sl = &lme.channels[ci].slots[si];
                if (_stricmp(sl->name, "Back") == 0) CopyStr(sl->description, sizeof(sl->description), "Back");
                else if (_stricmp(sl->name, "LayoutEditor") == 0) CopyStr(sl->description, sizeof(sl->description), "Layout Editor");
                else if (_stricmp(sl->name, "grid4x2") == 0) CopyStr(sl->description, sizeof(sl->description), "4x2 Grid");
                else if (_stricmp(sl->name, "classic_metro") == 0) CopyStr(sl->description, sizeof(sl->description), "Classic Metro");
                else if (_stricmp(sl->name, "hero_center") == 0) CopyStr(sl->description, sizeof(sl->description), "Center Hero");
                else if (_stricmp(sl->name, "minimal_hero") == 0) CopyStr(sl->description, sizeof(sl->description), "Minimal");
            }
        }
        char* ebuf = static_cast<char*>(malloc(65536));
        if (ebuf) {
            DWORD elen = 0;
            if (BuildDashHomeXml(&lme, ebuf, 65536, &elen))
                WriteFileAtomic("metro360:\\layouts_en.xml", ebuf, elen);
            free(ebuf);
        }
    }
    return ok;
}

int ScanPresets(PresetInfo* out_list, int max_count) {
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("metro360:\\layouts\\*.xml", &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int count = 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && count < max_count) {
            size_t len = strlen(fd.cFileName);
            if (len > 4 && _stricmp(fd.cFileName + len - 4, ".xml") == 0) {
                CopyStr(out_list[count].file, sizeof(out_list[count].file), fd.cFileName);
                CopyStr(out_list[count].id, sizeof(out_list[count].id), fd.cFileName);
                out_list[count].id[len - 4] = '\0';
                _snprintf(out_list[count].preview, sizeof(out_list[count].preview) - 1, "%s.jpg", out_list[count].id);

                // Friendly titles for built-in presets
                if (_stricmp(out_list[count].id, "grid4x2") == 0)
                    CopyStr(out_list[count].title, sizeof(out_list[count].title), LocStr("\xD0\xA1\xD0\xB5\xD1\x82\xD0\xBA\xD0\xB0 4x2", "4x2 Grid"));
                else if (_stricmp(out_list[count].id, "classic_metro") == 0)
                    CopyStr(out_list[count].title, sizeof(out_list[count].title), LocStr("\xD0\x9A\xD0\xBB\xD0\xB0\xD1\x81\xD1\x81\xD0\xB8\xD0\xBA\xD0\xB0 Metro", "Classic Metro"));
                else if (_stricmp(out_list[count].id, "hero_center") == 0)
                    CopyStr(out_list[count].title, sizeof(out_list[count].title), LocStr("\xD0\x93\xD0\xB5\xD1\x80\xD0\xBE\xD0\xB9 \xD0\xBF\xD0\xBE \xD1\x86\xD0\xB5\xD0\xBD\xD1\x82\xD1\x80\xD1\x83", "Center Hero"));
                else if (_stricmp(out_list[count].id, "minimal_hero") == 0)
                    CopyStr(out_list[count].title, sizeof(out_list[count].title), LocStr("\xD0\x9C\xD0\xB8\xD0\xBD\xD0\xB8\xD0\xBC\xD0\xB0\xD0\xBB\xD0\xB8\xD0\xB7\xD0\xBC", "Minimal"));
                else
                    CopyStr(out_list[count].title, sizeof(out_list[count].title), out_list[count].id);
                count++;
            }
        }
    } while (FindNextFileA(h, &fd) && count < max_count);
    FindClose(h);
    return count;
}

bool RenderPresetPreviewJpeg(const DashManifest* m, const char* title, const char* out_path, ULONG accent_rgb) {
    (void)title;
    if (!m || !out_path) return false;
    const int W = 512, H = 512;
    unsigned char* img = static_cast<unsigned char*>(malloc(W * H * 3));
    if (!img) return false;

    AccentPalette pal;
    ComputeAccentPalette(accent_rgb, &pal);
    const unsigned char ar = static_cast<unsigned char>((pal.tile_top >> 16) & 0xFF);
    const unsigned char ag = static_cast<unsigned char>((pal.tile_top >> 8)  & 0xFF);
    const unsigned char ab = static_cast<unsigned char>( pal.tile_top        & 0xFF);
    const unsigned char fr = static_cast<unsigned char>((pal.focus_mid >> 16) & 0xFF);
    const unsigned char fg = static_cast<unsigned char>((pal.focus_mid >> 8)  & 0xFF);
    const unsigned char fb = static_cast<unsigned char>( pal.focus_mid        & 0xFF);
    const unsigned char sr_c = static_cast<unsigned char>((pal.sheen >> 16) & 0xFF);
    const unsigned char sg_c = static_cast<unsigned char>((pal.sheen >> 8)  & 0xFF);
    const unsigned char sb_c = static_cast<unsigned char>( pal.sheen        & 0xFF);

    // Dark Metro card gradient
    for (int y = 0; y < H; ++y) {
        float t = static_cast<float>(y) / static_cast<float>(H - 1);
        unsigned char r = static_cast<unsigned char>(34.0f - 22.0f * t);
        unsigned char g = static_cast<unsigned char>(38.0f - 24.0f * t);
        unsigned char b = static_cast<unsigned char>(43.0f - 26.0f * t);
        FillRectRGB(img, W, H, 0, y, W, y + 1, r, g, b);
    }
    FillRectRGB(img, W, H, 0, 0, W, 10, ar, ag, ab);

    // Miniature 16:9 screen
    const int sx = 28, sy = 88, sw = 456, sh = 256;
    FillRectRGB(img, W, H, sx - 2, sy - 2, sx + sw + 2, sy + sh + 2, 74, 80, 88);
    for (int y = 0; y < sh; ++y) {
        float t = static_cast<float>(y) / static_cast<float>(sh - 1);
        unsigned char v = (t < 0.6f)
            ? static_cast<unsigned char>(66.0f + (176.0f - 66.0f) * (t / 0.6f))
            : static_cast<unsigned char>(176.0f - (176.0f - 148.0f) * ((t - 0.6f) / 0.4f));
        FillRectRGB(img, W, H, sx, sy + y, sx + sw, sy + y + 1, v, static_cast<unsigned char>(v + 3), static_cast<unsigned char>(v + 6));
    }

    // Mini tab bars
    int tx = sx + 28;
    for (int i = 0; i < m->channel_count && i < 4; ++i) {
        unsigned char c = (i == 0) ? 255 : 205;
        FillRectRGB(img, W, H, tx, sy + 24, tx + (i == 0 ? 54 : 42), sy + 32, c, c, c);
        tx += 66;
    }

    const DashChannel* ch = (m->channel_count > 0) ? &m->channels[0] : NULL;
    if (ch) {
        const TemplateDef* tpl = FindTemplate(ch->template_uri);
        float scale_x = static_cast<float>(sw - 56) / tpl->container_w;
        float scale_y = static_cast<float>(sh - 86) / tpl->container_h;
        float sc = (scale_x < scale_y) ? scale_x : scale_y;
        float gw = tpl->container_w * sc;
        float gh = tpl->container_h * sc;
        float gx = sx + (sw - gw) * 0.5f;
        float gy = sy + 48.0f + (static_cast<float>(sh - 86) - gh) * 0.5f;

        for (int i = 0; i < tpl->slot_count; ++i) {
            const SlotRect& sr = tpl->slots[i];
            int rx0 = static_cast<int>(gx + sr.x * sc);
            int ry0 = static_cast<int>(gy + sr.y * sc);
            int rx1 = static_cast<int>(gx + (sr.x + sr.w) * sc);
            int ry1 = static_cast<int>(gy + (sr.y + sr.h) * sc);
            if (i < ch->slot_count) {
                if (!ch->slots[i].enabled) {
                    FillRectRGB(img, W, H, rx0, ry0, rx1, ry1, 96, 104, 98);
                } else if (i == 0) {
                    FillRectRGB(img, W, H, rx0, ry0, rx1, ry1, fr, fg, fb);
                } else {
                    FillRectRGB(img, W, H, rx0, ry0, rx1, ry1, ar, ag, ab);
                }
                if (ch->slots[i].enabled) {
                    FillRectRGB(img, W, H, rx0, ry0, rx1, ry0 + 2, sr_c, sg_c, sb_c);
                } else {
                    FillRectRGB(img, W, H, rx0, ry0, rx1, ry0 + 2, 138, 144, 140);
                }
                int min_dim = ((rx1 - rx0) < (ry1 - ry0)) ? (rx1 - rx0) : (ry1 - ry0);
                DrawMiniGlyphRGB(img, W, H, GlyphForSlot(&ch->slots[i]), (rx0 + rx1) / 2, (ry0 + ry1) / 2 - 4, min_dim / 5 + 2);
            } else {
                FillRectRGB(img, W, H, rx0, ry0, rx1, ry1, 118, 122, 128);
            }
        }
    }

    // Mini (A) dot
    FillCircleRGB(img, W, H, sx + 32, sy + sh - 16, 6, 52, 198, 42);
    FillRectRGB(img, W, H, sx + 44, sy + sh - 19, sx + 92, sy + sh - 13, 232, 238, 240);
    // Subtle divider above reserved Xbox caption zone
    FillRectRGB(img, W, H, 28, 372, W - 28, 373, 54, 62, 70);

    JpgBuf jb;
    jb.cap = 65536;
    jb.len = 0;
    jb.data = static_cast<unsigned char*>(malloc(jb.cap));
    bool ok = false;
    if (jb.data && stbi_write_jpg_to_func(JpgWriteCallback, &jb, W, H, 3, img, 90)) {
        ok = WriteFileAtomic(out_path, jb.data, static_cast<DWORD>(jb.len));
    }
    if (jb.data) free(jb.data);
    free(img);
    return ok;
}

bool SavePresetWithPreview(const char* id, const char* title, const DashManifest* m, bool also_active) {
    char safe_id[48];
    SanitizeId(id, safe_id, sizeof(safe_id));

    CreateDirectoryA("metro360:\\layouts", NULL);
    CreateDirectoryA("metro360:\\previews", NULL);

    char* buf = static_cast<char*>(malloc(131072));
    if (!buf) return false;
    DWORD len = 0;
    if (!BuildDashHomeXml(m, buf, 131072, &len)) {
        free(buf);
        return false;
    }

    char xml_path[160], jpg_path[160];
    _snprintf(xml_path, sizeof(xml_path) - 1, "metro360:\\layouts\\%s.xml", safe_id);
    xml_path[sizeof(xml_path) - 1] = '\0';
    _snprintf(jpg_path, sizeof(jpg_path) - 1, "metro360:\\previews\\%s.jpg", safe_id);
    jpg_path[sizeof(jpg_path) - 1] = '\0';

    bool ok = WriteFileAtomic(xml_path, buf, len);
    if (ok && also_active) {
        ok = WriteFileAtomic("metro360:\\dashhome.xml", buf, len);
    }
    free(buf);
    if (!ok) return false;

    RenderPresetPreviewJpeg(m, title ? title : safe_id, jpg_path, LoadAccentColor());

    PresetInfo list[kMaxPresets];
    int n = ScanPresets(list, kMaxPresets);
    for (int i = 0; i < n; ++i) {
        if (_stricmp(list[i].id, safe_id) == 0 && title && title[0]) {
            CopyStr(list[i].title, sizeof(list[i].title), title);
        }
    }
    return RebuildLayoutsManifest(list, n);
}

int ScanHddXexFiles(XexEntry* out_list, int max_count) {
    int count = 0;
    const char* roots[] = {
        "hdd1:\\Apps",
        "hdd1:\\Utils",
        "hdd1:\\Games",
        "hdd1:\\Ports",
        "hdd1:\\Homebrew",
        "hdd1:\\Plugins\\metro360\\editor",
        "usb0:\\Games",
        "usb0:\\Ports",
        "usb0:\\Apps",
        "usb0:\\Homebrew",
    };
    for (int i = 0; i < 10 && count < max_count; ++i) {
        ScanDirXex(roots[i], 0, out_list, &count, max_count);
    }
    return count;
}

void SanitizeId(const char* in, char* out, size_t out_cap) {
    if (!out || out_cap == 0) return;
    size_t j = 0;
    for (const char* p = in ? in : ""; *p && j + 1 < out_cap && j < 40; ++p) {
        char c = *p;
        if ((c >= 'A' && c <= 'Z')) c = static_cast<char>(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-') {
            out[j++] = c;
        } else if (c == ' ') {
            out[j++] = '_';
        }
    }
    if (j == 0) {
        CopyStr(out, out_cap, "custom_layout");
        return;
    }
    out[j] = '\0';
}

namespace {

const AccentPreset kAccentPresets[10] = {
    { "107C10", 0x107C10u, "\xD0\x97\xD0\xB5\xD0\xBB\xD1\x91\xD0\xBD\xD1\x8B\xD0\xB9 Xbox",       "Xbox Green" },
    { "0063B1", 0x0063B1u, "\xD0\x9A\xD0\xBE\xD0\xB1\xD0\xB0\xD0\xBB\xD1\x8C\xD1\x82",             "Cobalt Blue" },
    { "C42B1C", 0xC42B1Cu, "\xD0\x90\xD0\xBB\xD1\x8B\xD0\xB9 \xD0\xBA\xD1\x80\xD0\xB0\xD1\x81\xD0\xBD\xD1\x8B\xD0\xB9", "Crimson Red" },
    { "744DA9", 0x744DA9u, "\xD0\xA4\xD0\xB8\xD0\xBE\xD0\xBB\xD0\xB5\xD1\x82\xD0\xBE\xD0\xB2\xD1\x8B\xD0\xB9", "Royal Purple" },
    { "D83B01", 0xD83B01u, "\xD0\x9E\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB6\xD0\xB5\xD0\xB2\xD1\x8B\xD0\xB9", "Sunset Orange" },
    { "008272", 0x008272u, "\xD0\x91\xD0\xB8\xD1\x80\xD1\x8E\xD0\xB7\xD0\xBE\xD0\xB2\xD1\x8B\xD0\xB9", "Emerald Teal" },
    { "C239B3", 0xC239B3u, "\xD0\xA0\xD0\xBE\xD0\xB7\xD0\xBE\xD0\xB2\xD1\x8B\xD0\xB9",             "Neon Magenta" },
    { "C19C00", 0xC19C00u, "\xD0\x97\xD0\xBE\xD0\xBB\xD0\xBE\xD1\x82\xD0\xBE",                     "Amber Gold" },
    { "464EB8", 0x464EB8u, "\xD0\x98\xD0\xBD\xD0\xB4\xD0\xB8\xD0\xB3\xD0\xBE",                     "Midnight Indigo" },
    { "525C68", 0x525C68u, "\xD0\x93\xD1\x80\xD0\xB0\xD1\x84\xD0\xB8\xD1\x82",                     "Graphite Slate" },
};

static int HexValEd(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static unsigned char ClampByteI(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return static_cast<unsigned char>(v);
}

static DWORD PackArgb(unsigned a, int r, int g, int b) {
    return ((a & 0xFFu) << 24) |
           (static_cast<DWORD>(ClampByteI(r)) << 16) |
           (static_cast<DWORD>(ClampByteI(g)) << 8) |
            static_cast<DWORD>(ClampByteI(b));
}

}  // namespace

const AccentPreset* GetAccentPresets(int* out_count) {
    if (out_count) *out_count = 10;
    return kAccentPresets;
}

void FormatAccentHex(ULONG rgb, char out[7]) {
    static const char kHex[] = "0123456789ABCDEF";
    rgb &= 0xFFFFFFu;
    out[0] = kHex[(rgb >> 20) & 0xF];
    out[1] = kHex[(rgb >> 16) & 0xF];
    out[2] = kHex[(rgb >> 12) & 0xF];
    out[3] = kHex[(rgb >> 8)  & 0xF];
    out[4] = kHex[(rgb >> 4)  & 0xF];
    out[5] = kHex[ rgb        & 0xF];
    out[6] = '\0';
}

ULONG LoadAccentColor() {
    char* buf = NULL;
    DWORD sz = 0;
    if (!LoadFileToBuffer("metro360:\\accent.txt", &buf, &sz) || !buf || sz < 6) {
        if (buf) free(buf);
        return 0x107C10u;
    }
    const char* s = buf;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') ++s;
    if (*s == '#') ++s;
    ULONG val = 0;
    bool ok = true;
    for (int i = 0; i < 6; ++i) {
        int d = HexValEd(s[i]);
        if (d < 0) { ok = false; break; }
        val = (val << 4) | static_cast<ULONG>(d);
    }
    free(buf);
    return ok ? (val & 0xFFFFFFu) : 0x107C10u;
}

bool SaveAccentColor(ULONG rgb) {
    char hex[7];
    FormatAccentHex(rgb, hex);
    return WriteFileAtomic("metro360:\\accent.txt", hex, 6);
}

void ComputeAccentPalette(ULONG base_rgb, AccentPalette* out) {
    if (!out) return;
    const int r = static_cast<int>((base_rgb >> 16) & 0xFFu);
    const int g = static_cast<int>((base_rgb >> 8)  & 0xFFu);
    const int b = static_cast<int>( base_rgb        & 0xFFu);

    out->tile_top    = PackArgb(255, r, g, b);
    out->tile_bot    = PackArgb(255, (r * 86) / 100, (g * 86) / 100, (b * 86) / 100);
    out->hero        = PackArgb(255, r + 10, g + 10, b + 10);
    out->focus_top   = PackArgb(255, r + (255 - r) * 32 / 100, g + (255 - g) * 32 / 100, b + (255 - b) * 32 / 100);
    out->focus_mid   = PackArgb(255, r + (255 - r) * 14 / 100, g + (255 - g) * 14 / 100, b + (255 - b) * 14 / 100);
    out->focus_bot   = PackArgb(255, (r * 92) / 100, (g * 92) / 100, (b * 92) / 100);
    out->sheen       = PackArgb(150, r + (255 - r) * 65 / 100, g + (255 - g) * 65 / 100, b + (255 - b) * 65 / 100);
    out->badge       = PackArgb(255, r + (255 - r) * 42 / 100, g + (255 - g) * 42 / 100, b + (255 - b) * 42 / 100);
    out->peek_top    = PackArgb(115, r + 6, g + 6, b + 6);
    out->peek_bot    = PackArgb(115, (r * 92) / 100, (g * 92) / 100, (b * 92) / 100);
    out->card_bg_top = PackArgb(255, 28 + (r * 16) / 255, 30 + (g * 16) / 255, 34 + (b * 16) / 255);
    out->card_bg_bot = PackArgb(255, 18 + (r * 10) / 255, 20 + (g * 10) / 255, 23 + (b * 10) / 255);
}

// =========================================================================
// Games & Apps Library JSON, Multi-Page Manifests, Scanner & HTTP Boxart
// =========================================================================

namespace {

static void JsonEscape(const char* in, char* out, size_t cap) {
    size_t j = 0;
    for (const char* p = in ? in : ""; *p && j + 2 < cap; ++p) {
        if (*p == '"' || *p == '\\') {
            out[j++] = '\\';
            out[j++] = *p;
        } else if (static_cast<unsigned char>(*p) >= 0x20) {
            out[j++] = *p;
        }
    }
    out[j] = '\0';
}

static void Utf8AppendCodepoint(char* out, size_t cap, size_t* io_j, unsigned int cp) {
    if (cp < 0x80u) {
        if (*io_j + 1 < cap) out[(*io_j)++] = static_cast<char>(cp);
    } else if (cp < 0x800u) {
        if (*io_j + 2 < cap) {
            out[(*io_j)++] = static_cast<char>(0xC0u | (cp >> 6));
            out[(*io_j)++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        }
    } else if (cp < 0x10000u) {
        if (*io_j + 3 < cap) {
            out[(*io_j)++] = static_cast<char>(0xE0u | (cp >> 12));
            out[(*io_j)++] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out[(*io_j)++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        }
    } else if (cp <= 0x10FFFFu) {
        if (*io_j + 4 < cap) {
            out[(*io_j)++] = static_cast<char>(0xF0u | (cp >> 18));
            out[(*io_j)++] = static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
            out[(*io_j)++] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out[(*io_j)++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        }
    }
}

static bool ParseHex4(const char* p, const char* end, unsigned int* out_val) {
    if (p + 4 > end) return false;
    unsigned int v = 0;
    for (int i = 0; i < 4; ++i) {
        int d = HexValEd(p[i]);
        if (d < 0) return false;
        v = (v << 4) | static_cast<unsigned int>(d);
    }
    *out_val = v;
    return true;
}

static bool JsonReadField(const char* obj_start, const char* obj_end, const char* key, char* out, size_t cap) {
    if (!out || cap == 0) return false;
    out[0] = '\0';
    char pat[48];
    _snprintf(pat, sizeof(pat) - 1, "\"%s\"", key);
    pat[sizeof(pat) - 1] = '\0';
    const char* p = strstr(obj_start, pat);
    if (!p || p >= obj_end) return false;
    p = strchr(p + strlen(pat), ':');
    if (!p || p >= obj_end) return false;
    ++p;
    while (p < obj_end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
    if (p >= obj_end || *p != '"') return false;
    ++p;
    size_t j = 0;
    while (p < obj_end && *p != '"' && j + 1 < cap) {
        if (*p == '\\' && (p + 1) < obj_end) {
            ++p;
            char esc = *p++;
            if (esc == 'u') {
                unsigned int cp = 0;
                if (ParseHex4(p, obj_end, &cp)) {
                    p += 4;
                    if (cp >= 0xD800u && cp <= 0xDBFFu && (p + 6) <= obj_end && p[0] == '\\' && p[1] == 'u') {
                        unsigned int low = 0;
                        if (ParseHex4(p + 2, obj_end, &low) && low >= 0xDC00u && low <= 0xDFFFu) {
                            p += 6;
                            cp = 0x10000u + (((cp - 0xD800u) << 10) | (low - 0xDC00u));
                        }
                    }
                    Utf8AppendCodepoint(out, cap, &j, cp);
                } else {
                    out[j++] = 'u';
                }
            } else if (esc == 'n') {
                out[j++] = '\n';
            } else if (esc == 'r') {
                out[j++] = '\r';
            } else if (esc == 't') {
                out[j++] = '\t';
            } else if (esc == 'b') {
                out[j++] = '\b';
            } else if (esc == 'f') {
                out[j++] = '\f';
            } else {
                out[j++] = esc;
            }
        } else {
            out[j++] = *p++;
        }
    }
    out[j] = '\0';
    return j > 0;
}

static void ParseLibArray(const char* json, const char* key, const char* kind, LibraryEntry* out_items, int* io_cnt, int max_count) {
    char pat[32];
    _snprintf(pat, sizeof(pat) - 1, "\"%s\"", key);
    pat[sizeof(pat) - 1] = '\0';
    const char* p = strstr(json, pat);
    if (!p) return;
    p = strchr(p, '[');
    if (!p) return;
    ++p;
    while (*io_cnt < max_count) {
        const char* os = strchr(p, '{');
        const char* arr_end = strchr(p, ']');
        if (!os || (arr_end && arr_end < os)) break;
        const char* oe = strchr(os, '}');
        if (!oe) break;
        LibraryEntry& e = out_items[(*io_cnt)++];
        ZeroMemory(&e, sizeof(e));
        CopyStr(e.kind, sizeof(e.kind), kind);
        JsonReadField(os, oe, "id", e.id, sizeof(e.id));
        JsonReadField(os, oe, "title", e.title, sizeof(e.title));
        JsonReadField(os, oe, "launchPath", e.launch, sizeof(e.launch));
        JsonReadField(os, oe, "titleId", e.title_id, sizeof(e.title_id));
        JsonReadField(os, oe, "coverFile", e.cover, sizeof(e.cover));
        JsonReadField(os, oe, "iconPath", e.icon, sizeof(e.icon));
        if (!e.icon[0]) CopyStr(e.icon, sizeof(e.icon), strcmp(kind, "app") == 0 ? "common://ico_64x_Apps.png" : "common://ico_64x_controller.png");
        if (!e.id[0]) SanitizeId(e.title, e.id, sizeof(e.id));
        p = oe + 1;
    }
}

static bool IsEightHexEd(const char* s) {
    if (!s || strlen(s) != 8) return false;
    for (int i = 0; i < 8; ++i) {
        if (HexValEd(s[i]) < 0) return false;
    }
    return true;
}

static bool ReadXexTidEd(const char* path, char out_tid[9]) {
    out_tid[0] = '\0';
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    BYTE hdr[4096];
    DWORD got = 0;
    BOOL ok = ReadFile(h, hdr, sizeof(hdr), &got, NULL);
    if (!ok || got < 0x20 || memcmp(hdr, "XEX2", 4) != 0) {
        CloseHandle(h);
        return false;
    }
    const DWORD opt_cnt = *reinterpret_cast<const DWORD*>(hdr + 0x14);
    bool found = false;
    for (DWORD i = 0; i < opt_cnt && i < 256; ++i) {
        const DWORD off = 0x18u + i * 8u;
        if (off + 8u > got) break;
        const DWORD key = *reinterpret_cast<const DWORD*>(hdr + off);
        const DWORD val = *reinterpret_cast<const DWORD*>(hdr + off + 4u);
        if (key == 0x00040006u) {
            DWORD tid = 0;
            if (val + 0x10u <= got) {
                tid = *reinterpret_cast<const DWORD*>(hdr + val + 0x0Cu);
                found = (tid != 0 && tid != 0xFFFF0000u && tid != 0xFFFFFFFFu);
            } else if (SetFilePointer(h, static_cast<LONG>(val + 0x0Cu), NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER) {
                DWORD g2 = 0;
                if (ReadFile(h, &tid, 4, &g2, NULL) && g2 == 4 &&
                    tid != 0 && tid != 0xFFFF0000u && tid != 0xFFFFFFFFu) found = true;
            }
            if (found) {
                _snprintf(out_tid, 9, "%08lX", static_cast<unsigned long>(tid));
                out_tid[8] = '\0';
            }
            break;
        }
    }
    CloseHandle(h);
    return found;
}

static bool ReadStfsEd(const char* path, char out_tid[9], DWORD* out_type, char out_name[96]) {
    out_tid[0] = '\0'; out_name[0] = '\0'; *out_type = 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    BYTE buf[0x600];
    DWORD got = 0;
    BOOL ok = ReadFile(h, buf, sizeof(buf), &got, NULL);
    CloseHandle(h);
    if (!ok || got < 0x520u) return false;
    if (memcmp(buf, "CON ", 4) != 0 && memcmp(buf, "LIVE", 4) != 0 && memcmp(buf, "PIRS", 4) != 0) return false;
    *out_type = *reinterpret_cast<const DWORD*>(buf + 0x344);
    DWORD tid = *reinterpret_cast<const DWORD*>(buf + 0x360);
    if (tid != 0) {
        _snprintf(out_tid, 9, "%08lX", static_cast<unsigned long>(tid));
        out_tid[8] = '\0';
    }
    WCHAR wname[65];
    ZeroMemory(wname, sizeof(wname));
    memcpy(wname, buf + 0x411, 64 * sizeof(WCHAR));
    WideCharToMultiByte(CP_UTF8, 0, wname, -1, out_name, 95, NULL, NULL);
    out_name[95] = '\0';
    TrimInPlace(out_name);
    return true;
}

static bool HasLibLaunch(const LibraryEntry* items, int cnt, const char* launch) {
    for (int i = 0; i < cnt; ++i) {
        if (_stricmp(items[i].launch, launch) == 0) return true;
    }
    return false;
}

static void EnsureUniqueId(const LibraryEntry* items, int cnt, const char* raw, char out_id[48]) {
    char base[40];
    SanitizeId(raw, base, sizeof(base));
    CopyStr(out_id, 48, base);
    int n = 2;
    for (;;) {
        bool dup = false;
        for (int i = 0; i < cnt; ++i) {
            if (_stricmp(items[i].id, out_id) == 0) { dup = true; break; }
        }
        if (!dup) break;
        _snprintf(out_id, 47, "%s_%d", base, n++);
        out_id[47] = '\0';
    }
}

static void ScanLibXexRec(const char* dir, const char* kind, int depth, LibraryEntry* out_items, int* io_cnt, int max_count) {
    if (depth > 2 || *io_cnt >= max_count) return;
    char pat[260];
    _snprintf(pat, sizeof(pat) - 1, "%s\\*", dir);
    pat[sizeof(pat) - 1] = '\0';
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;

    bool has_def = false;
    char def_path[260];
    def_path[0] = '\0';
    struct Sub { char name[128]; bool is_dir; };
    Sub subs[32];
    int scnt = 0;
    do {
        if (fd.cFileName[0] == '.' && (fd.cFileName[1] == '\0' || (fd.cFileName[1] == '.' && fd.cFileName[2] == '\0'))) continue;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            if (scnt < 32) { CopyStr(subs[scnt].name, 128, fd.cFileName); subs[scnt].is_dir = true; scnt++; }
        } else if (_stricmp(fd.cFileName, "default.xex") == 0) {
            has_def = true;
            _snprintf(def_path, sizeof(def_path) - 1, "%s\\%s", dir, fd.cFileName);
            def_path[sizeof(def_path) - 1] = '\0';
        } else {
            size_t len = strlen(fd.cFileName);
            if (len > 4 && _stricmp(fd.cFileName + len - 4, ".xex") == 0 && _stricmp(fd.cFileName, "metro360-redux.xex") != 0 && scnt < 32) {
                CopyStr(subs[scnt].name, 128, fd.cFileName);
                subs[scnt].is_dir = false;
                scnt++;
            }
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);

    if (has_def && depth >= 1 && *io_cnt < max_count) {
        if (!HasLibLaunch(out_items, *io_cnt, def_path)) {
            LibraryEntry& e = out_items[*io_cnt];
            ZeroMemory(&e, sizeof(e));
            const char* slash = strrchr(dir, '\\');
            CopyStr(e.kind, sizeof(e.kind), kind);
            CopyStr(e.title, sizeof(e.title), slash ? slash + 1 : dir);
            CopyStr(e.launch, sizeof(e.launch), def_path);
            CopyStr(e.icon, sizeof(e.icon), strcmp(kind, "app") == 0 ? "common://ico_64x_Apps.png" : "common://ico_64x_controller.png");
            ReadXexTidEd(def_path, e.title_id);
            EnsureUniqueId(out_items, *io_cnt, e.title, e.id);
            (*io_cnt)++;
        }
        return;
    }

    for (int i = 0; i < scnt && *io_cnt < max_count; ++i) {
        char full[260];
        _snprintf(full, sizeof(full) - 1, "%s\\%s", dir, subs[i].name);
        full[sizeof(full) - 1] = '\0';
        if (subs[i].is_dir) {
            if (_stricmp(subs[i].name, "metro360") != 0) ScanLibXexRec(full, kind, depth + 1, out_items, io_cnt, max_count);
        } else if (!HasLibLaunch(out_items, *io_cnt, full)) {
            LibraryEntry& e = out_items[*io_cnt];
            ZeroMemory(&e, sizeof(e));
            char stem[96];
            CopyStr(stem, sizeof(stem), subs[i].name);
            char* dot = strrchr(stem, '.');
            if (dot) *dot = '\0';
            CopyStr(e.kind, sizeof(e.kind), kind);
            CopyStr(e.title, sizeof(e.title), stem);
            CopyStr(e.launch, sizeof(e.launch), full);
            CopyStr(e.icon, sizeof(e.icon), strcmp(kind, "app") == 0 ? "common://ico_64x_Apps.png" : "common://ico_64x_controller.png");
            ReadXexTidEd(full, e.title_id);
            EnsureUniqueId(out_items, *io_cnt, stem, e.id);
            (*io_cnt)++;
        }
    }
}

extern "C" {
    int    WINAPI NetDll_XNetStartup(DWORD xnc, XNetStartupParams* xnsp);
    int    WINAPI NetDll_WSAStartup(DWORD xnc, WORD wVersionRequested, LPWSADATA lpWSAData);
    int    WINAPI NetDll_XNetDnsLookup(DWORD xnc, const char* pszHost, WSAEVENT hEvent, XNDNS** ppXNDns);
    int    WINAPI NetDll_XNetDnsRelease(DWORD xnc, XNDNS* pxndns);
    SOCKET WINAPI NetDll_socket(DWORD xnc, int af, int type, int protocol);
    int    WINAPI NetDll_setsockopt(DWORD xnc, SOCKET s, int level, int optname, const char* optval, int optlen);
    int    WINAPI NetDll_connect(DWORD xnc, SOCKET s, const struct sockaddr* name, int namelen);
    int    WINAPI NetDll_send(DWORD xnc, SOCKET s, const char* buf, int len, int flags);
    int    WINAPI NetDll_recv(DWORD xnc, SOCKET s, char* buf, int len, int flags);
    int    WINAPI NetDll_closesocket(DWORD xnc, SOCKET s);
}

static bool g_ed_net_inited = false;

static bool EnsureEditorNet() {
    if (g_ed_net_inited) return true;
    XNetStartupParams xnsp;
    ZeroMemory(&xnsp, sizeof(xnsp));
    xnsp.cfgSizeOfStruct = sizeof(xnsp);
    xnsp.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
    if (NetDll_XNetStartup(2, &xnsp) != 0) return false;
    WSADATA wsa;
    if (NetDll_WSAStartup(2, MAKEWORD(2, 2), &wsa) != 0) return false;
    g_ed_net_inited = true;
    return true;
}

}  // namespace

int LoadLibraryJson(LibraryEntry* out_items, int max_count) {
    if (!out_items || max_count <= 0) return 0;
    char* buf = NULL;
    DWORD sz = 0;
    if (!LoadFileToBuffer("metro360:\\library.json", &buf, &sz) || !buf) {
        if (buf) free(buf);
        return 0;
    }
    int cnt = 0;
    ParseLibArray(buf, "games", "game", out_items, &cnt, max_count);
    ParseLibArray(buf, "apps",  "app",  out_items, &cnt, max_count);
    free(buf);
    return cnt;
}

bool SaveLibraryJson(const LibraryEntry* items, int count) {
    char* buf = static_cast<char*>(malloc(65536));
    if (!buf) return false;
    size_t pos = 0;
    pos += _snprintf(buf + pos, 65535 - pos, "{\n");

    const char* sections[2] = { "games", "apps" };
    const char* kinds[2]    = { "game",  "app" };
    for (int s = 0; s < 2; ++s) {
        pos += _snprintf(buf + pos, 65535 - pos, "  \"%s\": [\n", sections[s]);
        bool first = true;
        for (int i = 0; i < count && pos < 64500; ++i) {
            if (_stricmp(items[i].kind, kinds[s]) != 0) continue;
            char jid[96], jt[192], jl[320], jtid[32], jc[128], ji[192];
            JsonEscape(items[i].id, jid, sizeof(jid));
            JsonEscape(items[i].title, jt, sizeof(jt));
            JsonEscape(items[i].launch, jl, sizeof(jl));
            JsonEscape(items[i].title_id, jtid, sizeof(jtid));
            JsonEscape(items[i].cover, jc, sizeof(jc));
            JsonEscape(items[i].icon, ji, sizeof(ji));
            pos += _snprintf(buf + pos, 65535 - pos,
                             "%s    {\"id\":\"%s\",\"kind\":\"%s\",\"title\":\"%s\",\"launchPath\":\"%s\",\"titleId\":\"%s\",\"coverFile\":\"%s\",\"iconPath\":\"%s\"}",
                             first ? "" : ",\n", jid, kinds[s], jt, jl, jtid, jc, ji);
            first = false;
        }
        pos += _snprintf(buf + pos, 65535 - pos, "\n  ]%s\n", s == 0 ? "," : "");
    }
    pos += _snprintf(buf + pos, 65535 - pos, "}\n");
    bool ok = WriteFileAtomic("metro360:\\library.json", buf, static_cast<DWORD>(pos));
    free(buf);
    return ok;
}

int ScanConsoleMedia(LibraryEntry* out_items, int count, int max_count) {
    if (!out_items || max_count <= 0) return count;
    // GOD / XBLA packages
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("hdd1:\\Content\\0000000000000000\\*", &fd);
    if (h != INVALID_HANDLE_VALUE) {
        char tids[96][12];
        int tcnt = 0;
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 && IsEightHexEd(fd.cFileName) && tcnt < 96) {
                CopyStr(tids[tcnt++], 12, fd.cFileName);
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);

        const char* subs[2] = { "00007000", "000D0000" };
        for (int t = 0; t < tcnt && count < max_count; ++t) {
            for (int s = 0; s < 2 && count < max_count; ++s) {
                char pat[160];
                _snprintf(pat, sizeof(pat) - 1, "hdd1:\\Content\\0000000000000000\\%s\\%s\\*", tids[t], subs[s]);
                pat[sizeof(pat) - 1] = '\0';
                WIN32_FIND_DATAA pfd;
                HANDLE hp = FindFirstFileA(pat, &pfd);
                if (hp == INVALID_HANDLE_VALUE) continue;
                do {
                    if ((pfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
                    if (pfd.nFileSizeHigh == 0 && pfd.nFileSizeLow < 0x1000u) continue;
                    if (count >= max_count) break;
                    char pkg[220], launch[240];
                    _snprintf(pkg, sizeof(pkg) - 1, "hdd1:\\Content\\0000000000000000\\%s\\%s\\%s", tids[t], subs[s], pfd.cFileName);
                    pkg[sizeof(pkg) - 1] = '\0';
                    _snprintf(launch, sizeof(launch) - 1, "@stfs:%s", pkg);
                    launch[sizeof(launch) - 1] = '\0';
                    if (HasLibLaunch(out_items, count, launch)) continue;
                    char tid[9], nm[96];
                    DWORD ct = 0;
                    if (ReadStfsEd(pkg, tid, &ct, nm) && (ct == 0x00007000u || ct == 0x000D0000u)) {
                        LibraryEntry& e = out_items[count];
                        ZeroMemory(&e, sizeof(e));
                        CopyStr(e.kind, sizeof(e.kind), "game");
                        CopyStr(e.title_id, sizeof(e.title_id), tid[0] ? tid : tids[t]);
                        CopyStr(e.title, sizeof(e.title), nm[0] ? nm : tids[t]);
                        CopyStr(e.launch, sizeof(e.launch), launch);
                        CopyStr(e.icon, sizeof(e.icon), "common://ico_64x_controller.png");
                        EnsureUniqueId(out_items, count, e.title, e.id);
                        count++;
                    }
                } while (FindNextFileA(hp, &pfd));
                FindClose(hp);
            }
        }
    }

    ScanLibXexRec("hdd1:\\Games",     "game", 0, out_items, &count, max_count);
    ScanLibXexRec("hdd1:\\Ports",     "game", 0, out_items, &count, max_count);
    ScanLibXexRec("hdd1:\\Apps",      "app",  0, out_items, &count, max_count);
    ScanLibXexRec("hdd1:\\Utils",     "app",  0, out_items, &count, max_count);
    ScanLibXexRec("hdd1:\\Homebrew",  "app",  0, out_items, &count, max_count);
    ScanLibXexRec("usb0:\\Games",     "game", 0, out_items, &count, max_count);
    ScanLibXexRec("usb0:\\Ports",     "game", 0, out_items, &count, max_count);
    ScanLibXexRec("usb0:\\Apps",      "app",  0, out_items, &count, max_count);
    ScanLibXexRec("usb0:\\Homebrew",  "app",  0, out_items, &count, max_count);
    return count;
}

bool ReadXexTitleIdEd(const char* xex_path, char out_tid[9]) {
    return ReadXexTidEd(xex_path, out_tid);
}

void InferTitleFromXexPath(const char* xex_path, char* out_title, size_t cap) {
    if (!out_title || cap == 0) return;
    out_title[0] = '\0';
    if (!xex_path || !xex_path[0]) return;

    char tmp[220];
    CopyStr(tmp, sizeof(tmp), xex_path);
    char* slash = strrchr(tmp, '\\');
    const char* fname = slash ? (slash + 1) : tmp;
    if (_stricmp(fname, "default.xex") == 0 && slash && slash > tmp) {
        *slash = '\0';
        char* pslash = strrchr(tmp, '\\');
        fname = pslash ? (pslash + 1) : tmp;
    }

    char clean[96];
    CopyStr(clean, sizeof(clean), fname);
    size_t len = strlen(clean);
    if (len > 4 && _stricmp(clean + len - 4, ".xex") == 0) {
        clean[len - 4] = '\0';
    }
    for (char* p = clean; *p; ++p) {
        if (*p == '_') *p = ' ';
    }
    if (clean[0] == '\0') CopyStr(clean, sizeof(clean), "Custom Title");
    CopyStr(out_title, cap, clean);
}

static int CmpBrowseEntry(const void* a, const void* b) {
    const BrowseEntry* ea = static_cast<const BrowseEntry*>(a);
    const BrowseEntry* eb = static_cast<const BrowseEntry*>(b);
    if (ea->is_dir != eb->is_dir) return ea->is_dir ? -1 : 1;
    return _stricmp(ea->name, eb->name);
}

int ListDirForXex(const char* dir_path, BrowseEntry* out_list, int max_count) {
    if (!out_list || max_count <= 0) return 0;
    int cnt = 0;

    if (!dir_path || dir_path[0] == '\0') {
        CopyStr(out_list[cnt].name, sizeof(out_list[cnt].name), "hdd1:\\");
        CopyStr(out_list[cnt].full_path, sizeof(out_list[cnt].full_path), "hdd1:");
        out_list[cnt].is_dir = true;
        cnt++;

        if (cnt < max_count) {
            WIN32_FIND_DATAA ufd;
            HANDLE hu = FindFirstFileA("usb0:\\*", &ufd);
            if (hu != INVALID_HANDLE_VALUE) {
                FindClose(hu);
                CopyStr(out_list[cnt].name, sizeof(out_list[cnt].name), "usb0:\\");
                CopyStr(out_list[cnt].full_path, sizeof(out_list[cnt].full_path), "usb0:");
                out_list[cnt].is_dir = true;
                cnt++;
            }
        }
        return cnt;
    }

    char clean_dir[220];
    CopyStr(clean_dir, sizeof(clean_dir), dir_path);
    size_t dlen = strlen(clean_dir);
    while (dlen > 0 && clean_dir[dlen - 1] == '\\') {
        clean_dir[--dlen] = '\0';
    }

    char pat[256];
    _snprintf(pat, sizeof(pat) - 1, "%s\\*", clean_dir);
    pat[sizeof(pat) - 1] = '\0';

    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;

    do {
        if (fd.cFileName[0] == '.' &&
            (fd.cFileName[1] == '\0' || (fd.cFileName[1] == '.' && fd.cFileName[2] == '\0'))) {
            continue;
        }
        bool is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (!is_dir) {
            size_t flen = strlen(fd.cFileName);
            if (flen <= 4 || _stricmp(fd.cFileName + flen - 4, ".xex") != 0) continue;
        }
        if (cnt >= max_count) break;
        BrowseEntry& e = out_list[cnt++];
        CopyStr(e.name, sizeof(e.name), fd.cFileName);
        _snprintf(e.full_path, sizeof(e.full_path) - 1, "%s\\%s", clean_dir, fd.cFileName);
        e.full_path[sizeof(e.full_path) - 1] = '\0';
        e.is_dir = is_dir;
    } while (FindNextFileA(h, &fd));
    FindClose(h);

    if (cnt > 1) {
        qsort(out_list, static_cast<size_t>(cnt), sizeof(BrowseEntry), CmpBrowseEntry);
    }
    return cnt;
}

bool DownloadXboxCoverHttp(const char* title_id, const char* out_jpg_path) {
    if (!IsEightHexEd(title_id) || !out_jpg_path) return false;
    if (!EnsureEditorNet()) return false;

    char tid_low[10];
    for (int i = 0; i < 8; ++i) {
        char c = title_id[i];
        tid_low[i] = (c >= 'A' && c <= 'F') ? static_cast<char>(c - 'A' + 'a') : c;
    }
    tid_low[8] = '\0';

    XNDNS* dns = NULL;
    if (NetDll_XNetDnsLookup(2, "download.xbox.com", NULL, &dns) != 0 || !dns) return false;
    for (int i = 0; i < 50 && dns->iStatus == WSAEINPROGRESS; ++i) Sleep(100);
    if (dns->iStatus != 0 || dns->cina == 0) {
        NetDll_XNetDnsRelease(2, dns);
        return false;
    }
    IN_ADDR host_ip = dns->aina[0];
    NetDll_XNetDnsRelease(2, dns);

    SOCKET s = NetDll_socket(2, AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return false;
    BOOL opt_true = TRUE;
    NetDll_setsockopt(2, s, SOL_SOCKET, 0x5801, reinterpret_cast<const char*>(&opt_true), sizeof(opt_true));
    DWORD timeout_ms = 6000;
    NetDll_setsockopt(2, s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));

    sockaddr_in addr;
    ZeroMemory(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr = host_ip;
    addr.sin_port = htons(80);
    if (NetDll_connect(2, s, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        NetDll_closesocket(2, s);
        return false;
    }

    char req[256];
    int rlen = _snprintf(req, sizeof(req) - 1,
        "GET /content/images/66acd000-77fe-1000-9115-d802%s/1033/boxartlg.jpg HTTP/1.0\r\n"
        "Host: download.xbox.com\r\n"
        "User-Agent: Xbox/2.0.17559.0\r\n"
        "Connection: close\r\n\r\n", tid_low);
    NetDll_send(2, s, req, rlen, 0);

    const DWORD kMaxBuf = 262144;
    BYTE* resp = static_cast<BYTE*>(malloc(kMaxBuf));
    if (!resp) { NetDll_closesocket(2, s); return false; }
    DWORD total = 0;
    while (total < kMaxBuf) {
        int n = NetDll_recv(2, s, reinterpret_cast<char*>(resp + total), static_cast<int>(kMaxBuf - total), 0);
        if (n <= 0) break;
        total += static_cast<DWORD>(n);
    }
    NetDll_closesocket(2, s);

    bool ok = false;
    if (total > 64) {
        // Check HTTP 200 and locate "\r\n\r\n"
        resp[total < kMaxBuf ? total : (kMaxBuf - 1)] = '\0';
        if (strstr(reinterpret_cast<const char*>(resp), " 200 ") != NULL) {
            const char* sep = strstr(reinterpret_cast<const char*>(resp), "\r\n\r\n");
            if (sep) {
                const BYTE* body = reinterpret_cast<const BYTE*>(sep + 4);
                DWORD blen = total - static_cast<DWORD>(body - resp);
                if (blen > 100 && body[0] == 0xFF && body[1] == 0xD8) {
                    CreateDirectoryA("metro360:\\covers", NULL);
                    ok = WriteFileAtomic(out_jpg_path, body, blen);
                }
            }
        }
    }
    free(resp);
    return ok;
}
