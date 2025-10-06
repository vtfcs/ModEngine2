#include "extension_set.h"

#include <spdlog/spdlog.h>

#include <psapi.h>
#include <windows.h>

using namespace spdlog;

namespace modengine {

using ModEngineExtensionInitializer = bool (__cdecl *)(ModEngineExtensionConnector*, ModEngineExtension**);
static constexpr auto&& ext_module_export_name = "InitializeModEngineExtension";
static constexpr auto&& ext_module_export_name_fallback = "modengine_ext_init";

struct ExtensionInfo {
    bool enabled;

    bool from_toml(ConfigReader& v) {
        enabled = v.read_config_option<bool>({ "enabled" }).value_or(false);
        return true;
    }
};

void ExtensionSet::load_extensions(const std::vector<fs::path>& dlls, bool enumerate_modules)
{
    if (enumerate_modules) {
        HMODULE in_proc_modules[1024];
        DWORD in_proc_modules_count;

        if (EnumProcessModules(GetCurrentProcess(), in_proc_modules, sizeof(in_proc_modules), &in_proc_modules_count)) {
            for (auto i = 0; i < (in_proc_modules_count / sizeof(HMODULE)); i++) {
                if (auto handle = in_proc_modules[i]; load_extension(handle) == 0) {
                    error(L"Failed to initialize ModEngine extension from pre-loaded DLL at base address {:p}", fmt::ptr((void*)handle));
                }
            }
        }
    }

    for (const auto& dll : dlls) {
        auto handle = GetModuleHandleW(dll.c_str());
        if (handle != nullptr) {
            continue; // already loaded by above, probably by lazy load or similar
        }

        auto lhandle = LoadLibraryW(dll.c_str());
        if (lhandle == nullptr) {
            error(L"Failed to load DLL {}", dll.wstring());
            continue;
        }

        info(L"Loaded external DLL {}", dll.wstring());

        if (auto res = load_extension(lhandle); res == LOAD_EXT_NOINTERFACE) {
            warn(L"External DLL {} at base address {:p} is not a ModEngine extension", dll.wstring(), fmt::ptr((void*)lhandle));
        }
        else if (res == LOAD_EXT_FAILED) {
            error(L"Failed to initialize ModEngine extension from external DLL {} at base address {:p}", dll.wstring(), fmt::ptr((void*)lhandle));
            FreeLibrary(lhandle);
        }
    }
}

ExtensionSet::LoadExtensionResult ExtensionSet::load_extension(HMODULE hModule)
{
    auto module_export = GetProcAddress(hModule, ext_module_export_name);
    if (module_export == nullptr) {
        module_export = GetProcAddress(hModule, ext_module_export_name_fallback);
        if (module_export == nullptr) {
            return LOAD_EXT_NOINTERFACE;
        }
    }

    auto init_func = reinterpret_cast<ModEngineExtensionInitializer>(module_export);

    ModEngineExtension* extension = nullptr;
    if (!init_func(m_connector, &extension)) {
        return LOAD_EXT_FAILED;
    }

    auto extension_id = extension->id();
    m_extension_modules[extension_id] = hModule;
    m_extensions[extension_id] = extension;
    return LOAD_EXT_OK;
}

void ExtensionSet::attach_all(Settings& settings)
{
    for (const auto &[id, ext] : m_extensions) {
        const auto ext_settings = settings.get_config_reader().read_config_object<ExtensionInfo>({"extension", id}).value_or(ExtensionInfo(false));

        if (ext_settings.enabled || id == "base") {
            info("Enabling extension {}", id);
            ext->on_attach();
            info("Enabled extension {}", id);
        }
    }
}

void ExtensionSet::attach(const std::string& id)
{
    if (!m_extensions.contains(id)) {
        return;
    }

    m_extensions[id]->on_attach();
}

void ExtensionSet::detach_all() {
    for (const auto &[id, ext] : m_extensions) {
        ext->on_detach();
    }
    m_extensions.clear();

    m_owned_extension_container.clear();

    for (const auto& [id, handle] : m_extension_modules) {
        if (!FreeLibrary(handle)) {
            warn("Failed to unload DLL handle {:p}", fmt::ptr((void*)handle));
        }
    }
    m_extension_modules.clear();
}


void ExtensionSet::detach(const std::string& id)
{
    if (!m_extensions.contains(id)) {
        return;
    }

    m_extensions[id]->on_detach();
    m_extensions.erase(id);

    m_owned_extension_container.erase(id);

    if (m_extension_modules.contains(id)) {
        if (auto handle = m_extension_modules[id]; !FreeLibrary(handle)) {
            warn("Failed to unload DLL handle {:p}", fmt::ptr((void*)handle));
        }

        m_extension_modules.erase(id);
    }
}

void ExtensionSet::reload(const std::string& id) {

}

void ExtensionSet::acquire(ModEngineExtension* extension) {
    m_owned_extension_container.insert(std::make_pair(std::string(extension->id()), std::unique_ptr<ModEngineExtension>(extension)));
}

}