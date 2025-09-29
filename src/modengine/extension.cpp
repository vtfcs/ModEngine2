
#include <modengine/extension.h>

#include "modengine/mod_engine.h"

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

static constexpr auto&& deprecated_api_msg = "Removed this function from API for Extension Connector V1";

void ModEngineExtensionConnectorV1::deprecated_register_hook(GameType type, legacy::Hook* hook) {
    throw std::runtime_error(deprecated_api_msg);
}

void ModEngineExtensionConnectorV1::deprecated_register_hook(GameType type, legacy::ScannedHook* hook) {
    throw std::runtime_error(deprecated_api_msg);
}

void ModEngineExtensionConnectorV1::deprecated_install_hooks() {
    throw std::runtime_error(deprecated_api_msg);
}

void ModEngineExtensionConnectorV1::deprecated_register_patch(GameType type, const std::string_view& signature, std::function<void(uintptr_t)> replace_callback) {
    throw std::runtime_error(deprecated_api_msg);
}

void ModEngineExtensionConnectorV1::deprecated_register_patch(GameType type, uint64_t addr, std::function<void(uintptr_t)> replace_callback) {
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

void ModEngineExtensionConnectorV2::register_patch(GameType type, const Patch& patch, void (*callback)(uintptr_t, void*), void* payload) {
    register_patch(type, patch, PatchFunction { callback, payload });
}

void ModEngineExtensionConnectorV2::register_scan(GameType type, const uint16_t* scan_pattern, int32_t num_symbols, void (*callback)(uintptr_t, void*), void* payload) {
    register_scan(type, ScanPattern { scan_pattern, num_symbols }, ScanFunction { callback, payload });
}

void ModEngineExtensionConnectorV2::register_patch(GameType type, const Patch& patch, PatchFunction function) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_patches.install(patch, std::move(function));
    }
    else {
        function.discard();
    }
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
    
    static constexpr int NEAR_CALL_LENGTH = 5;
    static constexpr int NEAR_JUMP_LENGTH = NEAR_CALL_LENGTH;
    static constexpr int NEAR_JUMP_OPCODE_START = 0xe9;

    addr += offst;
    if (mode == SCAN_CALL_INST) {
        // Assume near call x64 instruction for now
        int32_t offset = 0;
        std::memcpy(&offset, (void*)(addr + 1), sizeof(offset));
        uintptr_t address = addr + NEAR_CALL_LENGTH + (int64_t)offset;
        spdlog::debug("Jump offset is 0x{0:04x}. Final offset is 0x{1:08x}", offset, address);

        // If the called function starts with a JMP, it's a thunk function that needs to be followed
        if (*(uint8_t*)address == NEAR_JUMP_OPCODE_START) {
            std::memcpy(&offset, (void*)(address + 1), sizeof(offset));
            address += NEAR_JUMP_LENGTH + (int64_t)offset;
            spdlog::debug("Jump offset is 0x{0:04x}. Final offset is 0x{1:08x}", offset, address);
        }
        return address;
    }
    
    return addr;
}

void ModEngineExtension::register_scanned_hook(GameType type, Hook<GenericFunction>* hook, const ScanPattern& signature, int64_t offset, HookScanMode mode) {
    auto payload = new std::tuple(m_ext_connector, hook, offset, mode);
    using HookArgsPtr = decltype(payload);

    auto callback = +[](uintptr_t addr, void* p) {
        auto hook_args_ptr = reinterpret_cast<HookArgsPtr>(p);

        if (addr) {
            auto& [conn, hk, ofst, md] = *hook_args_ptr;
            hk->original = (GenericFunction*)func_scan_follow(addr, ofst, md);
            conn->register_hook(ALL, hk);
        }

        delete hook_args_ptr;
    };

    m_ext_connector->register_scan(type, signature, ScanFunction { callback, (void*)payload });
}

void ModEngineExtension::register_scanned_patch(GameType type, const ScanPattern& signature, int64_t offset, PatchFunction function, uint16_t patch_size, PatchMemoryType patch_mem_type) {
    auto payload = new std::tuple(m_ext_connector, offset, function, patch_size, patch_mem_type);
    using PatchArgsPtr = decltype(payload);

    auto callback = +[](uintptr_t addr, void* p) {
        auto patch_args_ptr = reinterpret_cast<PatchArgsPtr>(p);

        if (addr) {
            auto& [conn, ofst, fn, sz, tp] = *patch_args_ptr;
            conn->register_patch(ALL, Patch { addr + ofst, sz, tp }, fn);
        }

        delete patch_args_ptr;
    };

    m_ext_connector->register_scan(type, signature, ScanFunction { callback, (void*)payload });
}

}
