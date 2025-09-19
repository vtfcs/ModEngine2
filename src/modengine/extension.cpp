
#include <modengine/extension.h>

#include "modengine/mod_engine.h"

namespace modengine {

void ModEngineExtensionConnectorV1::register_hook(GameType type, legacy::Hook<GenericFunctionPointer>* hook)
{
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_hooks.install_acquire(new Hook<GenericFunctionPointer>(), hook);
    }
}

void ModEngineExtensionConnectorV1::register_hook(GameType type, legacy::ScannedHook<GenericFunctionPointer>* hook)
{
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_hooks.install_acquire(new Hook<GenericFunctionPointer>(), hook);
    }
}

void ModEngineExtensionConnectorV1::install_hooks() {
    m_mod_engine->m_hooks.hook_all();
}

void ModEngineExtensionConnectorV1::register_patch(GameType type, const std::string_view& signature, std::function<void(uintptr_t)> replace_callback) {
    if (m_mod_engine->game_info().is_supported(type)) {
        auto pattern = ScanPattern { signature.data(), {}, "<UNKNOWN>" };
        m_mod_engine->m_patches.push_back(std::make_unique<ScannedPatch>(std::move(pattern), 0, std::move(replace_callback), PATCH_MEM_DATA));
    }
}

void ModEngineExtensionConnectorV1::register_patch(GameType type, uint64_t addr, std::function<void(uintptr_t)> replace_callback) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_patches.push_back(std::make_unique<FixedPatch>(addr, std::move(replace_callback), 8, PATCH_MEM_DATA));
    }
}

lua_State* ModEngineExtensionConnectorV1::lua()
{
    auto state_view = m_mod_engine->m_script_host.get_state();
    return state_view.lua_state();
}

ConfigReader ModEngineExtensionConnectorV1::create_config_reader(const char** names, size_t names_len)
{

    toml::table* root = &m_mod_engine->m_settings.m_config;
    for (auto name_idx = 0; name_idx < names_len; name_idx++) {
        auto next = root->get(names[name_idx]);
        if (next != nullptr && next->is_table()) {
            root = next->as_table();
        } else {
            throw std::runtime_error("Error");
        }
    }

    auto path = m_mod_engine->get_settings().modengine_local_path();
    auto reader = ConfigReader(root, path);

    return reader;
}

ExtensionLogger* ModEngineExtensionConnectorV1::logger()
{
    return new ExtensionLogger();
}


void ModEngineExtensionConnectorV2::register_hook(GameType type, Hook<GenericFunctionPointer>* hook) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_hooks.install(hook);
    }
}

void ModEngineExtensionConnectorV2::register_hook(GameType type, Hook<GenericFunctionPointer>* hook, ScannedHookData scan_data) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_hooks.install(hook, std::move(scan_data));
    }
}

void ModEngineExtensionConnectorV2::register_patch(GameType type, const ScanPattern& pattern, std::function<void(uintptr_t)> replace_callback, PatchMemoryType patch_mem_type) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_patches.push_back(std::make_unique<ScannedPatch>(pattern, std::move(replace_callback), patch_mem_type));
    }
}

void ModEngineExtensionConnectorV2::register_patch(GameType type, const ScanPattern& pattern, int64_t offset, std::function<void(uintptr_t)> replace_callback, PatchMemoryType patch_mem_type) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_patches.push_back(std::make_unique<ScannedPatch>(pattern, offset, std::move(replace_callback), patch_mem_type));
    }
}

void ModEngineExtensionConnectorV2::register_patch(GameType type, uint64_t addr, std::function<void(uintptr_t)> replace_callback, uint16_t patch_size, PatchMemoryType patch_mem_type) {
    if (m_mod_engine->game_info().is_supported(type)) {
        m_mod_engine->m_patches.push_back(std::make_unique<FixedPatch>(addr, std::move(replace_callback), patch_size, patch_mem_type));
    }
}

}
