
#include <modengine/extension.h>

#include "modengine/mod_engine.h"
#include "modengine/util/platform.h"

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

static constexpr auto&& deprecated_api_msg = "Removed this function from API for Extension Connector V1";

void ModEngineExtensionConnectorV1::deprecated_register_hook(GameType, legacy::Hook*) {
    throw std::runtime_error(deprecated_api_msg);
}

void ModEngineExtensionConnectorV1::deprecated_register_hook(GameType, legacy::ScannedHook*) {
    throw std::runtime_error(deprecated_api_msg);
}

void ModEngineExtensionConnectorV1::deprecated_install_hooks() {
    throw std::runtime_error(deprecated_api_msg);
}

void ModEngineExtensionConnectorV1::deprecated_register_patch(GameType, const std::string_view&, std::function<void(uintptr_t)>) {
    throw std::runtime_error(deprecated_api_msg);
}

void ModEngineExtensionConnectorV1::deprecated_register_patch(GameType, uint64_t, std::function<void(uintptr_t)>) {
    throw std::runtime_error(deprecated_api_msg);
}

ConfigReader ModEngineExtensionConnectorV1::deprecated_create_config_reader(const char**, size_t) {
    throw std::runtime_error("Removed API for Extension Connector V1");
}

lua_State* ModEngineExtensionConnectorV1::lua() {
    auto state_view = m_mod_engine->m_script_host.get_state();
    return state_view.lua_state();
}

ExtensionLogger* ModEngineExtensionConnectorV1::logger() {
    return new ExtensionLogger();
}


bool ModEngineExtensionConnectorV2::create_config_reader_v(const char** names, size_t names_len, ConfigReaderData& config_reader) const {
    toml::table* root = &m_mod_engine->m_settings.m_config;
    auto keys = std::span(names, names_len);
    for (auto key : keys) {
        auto next = root->get(key);
        if (next != nullptr && next->is_table()) {
            root = next->as_table();
        }
        else {
            return false;
        }
    }

    auto path = m_mod_engine->get_settings().modengine_local_path();

    config_reader = { root, path.c_str() };
    return true;
}

void ModEngineExtensionConnectorV2::register_hook(GameType type, Hook<GenericFunction>* hook) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_hooks.install(hook);
    }
}

void ModEngineExtensionConnectorV2::register_patch(GameType type, const Patch& patch, const PatchFunction& patch_function) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_patches.install(patch, patch_function);
    }
    else {
        patch_function.discard();
    }
}

void ModEngineExtensionConnectorV2::register_scan(GameType type, const uint16_t* scan_pattern, int32_t num_symbols, const ScanFunction& scan_function) {
    register_scan(type, ScanPattern { scan_pattern, num_symbols }, scan_function);
}

void ModEngineExtensionConnectorV2::register_scan(GameType type, ScanPattern pattern, ScanFunction function) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_scans.schedule(std::move(pattern), std::move(function));
    }
    else {
        function.discard();
    }
}


void ModEngineExtensionConnectorV2::register_acquire_hook(GameType type, Hook<GenericFunction>* hook) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_hooks.install_acquire(hook);
    }
}

void ModEngineExtensionConnectorV2::acquire_extension(ModEngineExtension* extension) {
    m_mod_engine->m_extensions.acquire(extension);
}


static uintptr_t func_scan_follow(uintptr_t addr, int64_t offst, HookScanMode mode) {
    
    constexpr int NEAR_CALL_OPCODE_LENGTH = 1;
    constexpr int NEAR_JUMP_OPCODE_LENGTH = NEAR_CALL_OPCODE_LENGTH;
    constexpr int NEAR_JUMP_OPCODE_START = 0xe9;

    addr += offst;
    if (mode == SCAN_CALL_INST) {
        // Assume near call x64 instruction for now
        uintptr_t address = util::get_instruction_relative_address(addr, NEAR_CALL_OPCODE_LENGTH);

        // If the called function starts with a JMP, it's a thunk function that needs to be followed
        if (*(uint8_t*)address == NEAR_JUMP_OPCODE_START) {
            address = util::get_instruction_relative_address(address, NEAR_JUMP_OPCODE_LENGTH);
        }
        return address;
    }
    
    return addr;
}

void ModEngineExtension::register_scanned_hook(GameType type, Hook<GenericFunction>* hook, const ScanPattern& signature, int64_t offset, HookScanMode mode) {
    m_ext_connector->register_scan(type, signature, make_scan_function([conn = m_ext_connector, hk = hook, ofst = offset, md = mode](uintptr_t addr) {
        hk->original = (GenericFunction*)func_scan_follow(addr, ofst, md);
        conn->register_hook(ALL, hk);
    }));
}

void ModEngineExtension::register_scanned_patch(GameType type, const ScanPattern& signature, int64_t offset, PatchFunction function, uint16_t patch_size, PatchMemoryType patch_mem_type) {
    m_ext_connector->register_scan(type, signature, make_scan_function([conn = m_ext_connector, ofst = offset, fn = function, sz = patch_size, tp = patch_mem_type](uintptr_t addr) {
        conn->register_patch(ALL, Patch { addr + ofst, sz, tp }, fn);
    }));
}

}
