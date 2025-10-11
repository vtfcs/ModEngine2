#include "modengine/mod_engine.h"
#include "modengine/crash_handler.h"
#include "modengine/scripting/api.h"

#include "modengine/ext/base/base_extension.h"
#include "modengine/ext/debug_menu/ds3/debug_menu_ds3.h"
#include "modengine/ext/mod_loader/mod_loader_extension.h"
#include "modengine/ext/profiling/profiling_extension.h"
#include "modengine/ext/scylla/scyllahide_extension.h"
#include "modengine/ext/hoodie/hoodie_patcher_extension.h"
#include "modengine/ext/safe_havok/safe_havok_extension.h"
#include "modengine/ext/memory_tweaks/memory_tweaks_extension.h"

#include <sol_ImGui.h>
#include <fstream>
#include <chrono>

using namespace spdlog;
using namespace std::literals::chrono_literals;
using namespace modengine::ext;

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

ModEngine::ModEngine(GameInfo game, Settings settings, ModEngineConfig config)
    : m_config(config)
    , m_game(game)
    , m_scans()
    , m_hooks()
    , m_patches()
    , m_settings(settings)
    , m_extensions(new ModEngineExtensionConnectorV2(this))
{
    m_extensions.register_builtin_extension<ModEngineBaseExtension>();
    // m_extensions.register_builtin_extension<DebugMenuDS3Extension>();
    m_extensions.register_builtin_extension<ModLoaderExtension>();
    m_extensions.register_builtin_extension<HoodiePatcherExtension>();
    m_extensions.register_builtin_extension<SafeHavokExtension>();
    m_extensions.register_builtin_extension<MemoryTweaksExtension>();
    // m_extensions.register_builtin_extension<ProfilingExtension>();
    m_extensions.register_builtin_extension<ScyllaHideExtension>();
}

void ModEngine::attach()
{
    if (m_config.crash_reporting) {
        start_crash_report_uploads();
    }

    m_extensions.load_extensions(m_config.external_dlls, m_config.external_dll_enumeration);
    m_extensions.attach_all(m_settings);

    m_scans.process_all(*memory_scanner_global);

    auto patch_count = m_patches.apply_all();
    info("Applied {} patches", patch_count);

    if (m_hooks.hook_all() < 0) {
        error("Failed to register hooks");
    }

    auto lua = m_script_host.get_state();
#if 0
    sol_ImGui::Init(lua);
#endif
    modengine::scripting::bind_patch_api(this, lua);

    m_script_host.load_scripts(m_config.script_roots);

    if (m_config.script_reloading) {
        m_script_host.start_reload();
    }

    m_worker = std::thread(&ModEngine::run_worker, this);
}

void ModEngine::detach()
{
    m_hooks.unhook_all();
}

[[noreturn]] void ModEngine::run_worker()
{
    info("Starting worker thread");

    while (true) {
        std::this_thread::yield();
        std::this_thread::sleep_for(16ms);
    }
}

bool ModEngineConfig::from_toml(ConfigReader& reader) {
    crash_reporting = reader.read_config_option<bool>({"crash_reporting"}).value_or(true);
    debug = reader.read_config_option<bool>({"debug"}).value_or(false);
    defer_steam_init = reader.read_config_option<bool>({"defer_steam_init"}).value_or(false);

    external_dll_enumeration = reader.read_config_option<bool>({"external_dll_discovery"}).value_or(true);
    external_dlls = reader.read_config_options<fs::path>({"external_dlls"});

    script_reloading = reader.read_config_option<bool>({"script_reloading"}).value_or(false);
    script_roots = reader.read_config_options<fs::path>({"script_roots"});

    return true;
}
}