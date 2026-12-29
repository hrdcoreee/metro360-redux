// metro360-redux - DashLaunch system plugin skeleton for stock dash.xex (2.0.17559.0)
//
// Builds locally against the user's Xbox 360 XDK ($(XEDK)).
// No Microsoft headers, libraries, or dashboard binaries are shipped in this repository.

#include <cstdint>

#ifdef _XBOX
#include <xtl.h>
#endif

namespace metro360 {

constexpr std::uint16_t kTargetDashboardBuild = 17559;

// Known target configuration (to be populated as hooks are verified on hardware).
struct PluginConfig {
    bool hide_live_ads = true;
    bool enable_store_tile = true;
    const char* store_xex_path = "Hdd1:\\Apps\\MetroStore\\default.xex";
};

static PluginConfig g_config{};

static bool CheckDashboardVersion() {
    // TODO: Query XboxKrnlVersion->Build (expect kTargetDashboardBuild == 17559).
    return false;
}

static bool InstallDashHooks(void* dash_module_handle) {
    (void)dash_module_handle;
    // TODO:
    // 1. Resolve target addresses inside loaded dash.xex (2.0.17559.0).
    // 2. Patch/hook EPIX/slot loader to suppress dead Xbox Live ad tiles.
    // 3. Inject custom store tile action launching g_config.store_xex_path.
    return false;
}

static void MonitorDashboardLoop() {
    // TODO: Poll XamGetCurrentTitleId() / XNotify / module list until dash.xex (0xFFFE07D1)
    // is loaded, then call InstallDashHooks().
    (void)g_config;
}

}  // namespace metro360

#ifdef _XBOX
BOOL APIENTRY DllMain(HANDLE hModule, DWORD ulReason, LPVOID lpReserved) {
    (void)hModule;
    (void)lpReserved;

    if (ulReason == DLL_PROCESS_ATTACH) {
        if (!metro360::CheckDashboardVersion()) {
            return TRUE;  // Safely stay dormant on unsupported dashboard builds.
        }
        // TODO: Spawn background system thread running metro360::MonitorDashboardLoop().
    }
    return TRUE;
}
#endif
