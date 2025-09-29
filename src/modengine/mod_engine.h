#pragma once

#include "modengine/extension.h"
#include "modengine/extension_set.h"
#include "modengine/scan_set.h"
#include "modengine/hook_set.h"
#include "modengine/patch_set.h"
#include "modengine/game_info.h"
#include "modengine/patch.h"
#include "modengine/settings.h"
#include "script_host.h"
#include "overlay.h"

#include <spdlog/spdlog.h>
#include <map>

namespace modengine {

struct ModEngineConfig {
    bool crash_reporting;
    bool debug;
    bool defer_steam_init;

    std::vector<std::filesystem::path> external_dlls;
    bool external_dll_enumeration;

    std::vector<std::filesystem::path> script_roots;
    bool script_reloading;

    bool from_toml(ConfigReader &reader);
};

class ModEngine {
    friend class ModEngineExtensionConnectorV1;
    friend class ModEngineExtensionConnectorV2;

public:
    ModEngine(GameInfo game, Settings settings, ModEngineConfig config);

    void attach();
    void detach();

    ScriptHost& script_host()
    {
        return m_script_host;
    }

    const GameInfo& game_info() const
    {
        return m_game;
    }

    Settings& get_settings()
    {
        return m_settings;
    }

    Overlay& get_overlay()
    {
        return m_overlay;
    }

    [[noreturn]] void run_worker();
private:
    ModEngineConfig m_config;
    GameInfo m_game;
    ExtensionSet m_extensions;
    ScanSet m_scans;
    HookSet m_hooks;
    PatchSet m_patches;
    Overlay m_overlay;
    Settings m_settings;
    ScriptHost m_script_host;

    std::thread m_worker;
};

extern std::shared_ptr<ModEngine> mod_engine_global;

}
