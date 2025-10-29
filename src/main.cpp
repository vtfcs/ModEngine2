#include "modengine/crash_handler.h"
#include "modengine/logging.h"
#include "modengine/mod_engine.h"
#include "modengine/version.h"

#include <optional>
#include <windows.h>
#include <iostream>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <modengine/settings_loader.h>


/* DLL export with ordinal 1 to be used by Detours */
extern "C" __declspec(dllexport) void ModEngineDetourInjection() { }


namespace modengine {
extern std::shared_ptr<MemoryScanner> memory_scanner_global;
}

extern HANDLE g_hProcess = NULL;

using namespace modengine;
using namespace spdlog;

namespace fs = std::filesystem;

static HMODULE modengine_instance;
static fs::path modengine_path;
static fs::path game_path;

typedef int(WINAPI fnEntry)(void);

std::shared_ptr<ModEngine> modengine::mod_engine_global;
static auto hooked_entrypoint = Hook<fnEntry>();
static HookSet entry_hook_set;

std::shared_ptr<MemoryScanner> modengine::memory_scanner_global;


using SteamAPIInit_t = bool __cdecl();

static auto hooked_steam_init = Hook<SteamAPIInit_t>();


static constexpr DWORD MAX_PATH_NULL = MAX_PATH + 1;

static void mod_engine_start() {
    memory_scanner_global.reset(new MemoryScanner());

    try {
        mod_engine_global->attach();
    }
    catch (std::exception& e) {
        error("Failed to attach modengine: {}", e.what());
    }
}


static bool __cdecl tSteamAPIInit() {
    debug("Entering Steam API init");
    mod_engine_start();
    return hooked_steam_init.original();
}


static bool mod_engine_start_on_steam_init() {
    auto steamApi = GetModuleHandleW(L"steam_api64.dll");

    if (steamApi == NULL) {
        throw std::runtime_error("Unable to load Steam API DLL");
    }

    auto steamInit = GetProcAddress(steamApi, "SteamAPI_Init");

    if (steamInit == NULL) {
        error("Unable to find Steam initialization function");
        return false;
    }

    hooked_steam_init.original = reinterpret_cast<SteamAPIInit_t*>(steamInit);
    hooked_steam_init.replacement = &tSteamAPIInit;

    auto txn_status = DetourTransactionBegin();
    if (txn_status != NO_ERROR) {
        throw std::runtime_error("Unable to create a Detours transaction");
    }

    txn_status = DetourAttach((PVOID*)(&hooked_steam_init.original), (PVOID)hooked_steam_init.replacement);

    if (txn_status != NO_ERROR) {
        (void)DetourTransactionAbort();
        error("Failed to hook Steam API initialization");
        return false;
    }
    
    txn_status = DetourTransactionCommit();

    if (txn_status != NO_ERROR) {
        error("Failed to hook Steam API initialization");
        return false;
    }

    hooked_steam_init.applied = true;

    debug("Starting Mod Engine as Steam hook");

    return true;
}

int WINAPI modengine_entrypoint(void) {

    wchar_t dll_filename[MAX_PATH_NULL];

    // Grab the path to the modengine2.dll file, so we can locate the global
    // configuration from here if it exists.
    if (!GetModuleFileNameW(modengine_instance, dll_filename, MAX_PATH_NULL)) {
        return false;
    }

    modengine_path = fs::path(dll_filename).parent_path();
    if (modengine_path.filename() == "bin") {
        modengine_path = modengine_path.parent_path();
    }

    wchar_t game_filename[MAX_PATH_NULL];

    // Also get the path to the game executable, to support legacy use-cases of putting
    // mods in the game folder.
    if (!GetModuleFileNameW(nullptr, game_filename, MAX_PATH_NULL)) {
        return false;
    }

    game_path = fs::path(game_filename).parent_path();

    start_crash_handler(modengine_path, game_path);

    auto is_debugger_enabled = std::getenv("MODENGINE_DEBUG_GAME") != nullptr;
    if (is_debugger_enabled) {
        while (!IsDebuggerPresent()) {
            Sleep(100);
        }

        DebugBreak();
    }

    /* We need to restore any changes to entrypoint code.
     * Steam checks the signature of this */
    entry_hook_set.unhook_all();

    SettingsLoader settings_loader(modengine_path, game_path);
    Settings settings;

    auto logs_path = modengine_path / "logs";
    if (!fs::exists(logs_path)) {
        (void) fs::create_directory(logs_path);
    }

    auto logger = logging::setup_logger(logs_path, is_debugger_enabled);
    spdlog::set_default_logger(logger);

    auto settings_status = settings_loader.load(settings);
    auto config = settings.get_config_reader().read_config_object<ModEngineConfig>({ "modengine" }).value();

    if (config.debug && !is_debugger_enabled) {
        // Create debug console
        AllocConsole();
        FILE* stream;
        freopen_s(&stream, "CONOUT$", "w", stdout);
        freopen_s(&stream, "CONIN$", "r", stdin);

        logger->set_level(spdlog::level::trace);
        logger->sinks().push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
    }

    const auto game_info = GameInfo::from_current_module();
    if (!game_info) {
        error("Unable to detect a supported game");
        return false;
    }

    info("ModEngine version {} initializing for {} version {}", modengine::g_version, game_info->description(), game_info->version);
    info("Local settings loaded: {}, Global settings loaded: {}",
        settings_status.found_local_config,
        settings_status.found_global_config);
    info("Main thread ID: {}", GetCurrentThreadId());
    debug("Base address: {:#08x}", (uintptr_t)GetModuleHandle(NULL));

    mod_engine_global.reset(new ModEngine { *game_info, settings, config });

    if (!(config.defer_steam_init && mod_engine_start_on_steam_init())) { // short circuit
        debug("Starting Mod Engine before Process entry");
        mod_engine_start();
    }

    return hooked_entrypoint.original();
}

static bool attach(HMODULE hModule)
{
    modengine_instance = hModule;

    g_hProcess = GetCurrentProcess();
    
    hooked_entrypoint.original = reinterpret_cast<fnEntry*>(DetourGetEntryPoint(nullptr));
    hooked_entrypoint.replacement = modengine_entrypoint;
    entry_hook_set.install(reinterpret_cast<Hook<modengine::GenericFunction>*>(&hooked_entrypoint));
    entry_hook_set.hook_all();

    return true;
}

static bool detach()
{
    if (mod_engine_global != nullptr) {
        mod_engine_global->detach();
    }

    if (hooked_steam_init.applied) {
        DetourTransactionBegin();
        DetourDetach((PVOID*)(&hooked_steam_init.original), (PVOID)hooked_steam_init.replacement);
        DetourTransactionCommit();
    }

    return true;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID)
{
    if (DetourIsHelperProcess()) {
        return TRUE;
    }

    switch (dwReason) {
    case DLL_PROCESS_ATTACH:
        DetourRestoreAfterWith();
        return attach(hModule);
    case DLL_PROCESS_DETACH:
        return detach();
    }
    return TRUE;
}
