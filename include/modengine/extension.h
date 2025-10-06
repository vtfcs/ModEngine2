#pragma once

#include <memory>
#include <string>
#include <functional>
#include <array>

#include "modengine/util/scan_pattern.h"
#include "modengine/extension_logger.h"
#include "modengine/hook.h"
#include "modengine/patch.h"
#include "modengine/game_type.h"
#include "settings.h"

#include <sol/sol.hpp>
#include <spdlog/spdlog.h>

namespace modengine {

namespace legacy {
struct Hook;
struct ScannedHook;
}

class ModEngine;
class ModEngineExtension;

class ModEngineExtensionConnectorV1 {
public:
    ModEngineExtensionConnectorV1(ModEngine* mod_engine)
        : m_mod_engine(mod_engine)
    { }

protected:
    ModEngine* m_mod_engine;

public:
    virtual int connector_version() const {
        return 1;
    }

    virtual void deprecated_register_hook(GameType type, legacy::Hook* hook);
    virtual void deprecated_register_hook(GameType type, legacy::ScannedHook* hook);
    virtual void deprecated_install_hooks();

    virtual void deprecated_register_patch(GameType type, const std::string_view& signature, std::function<void(uintptr_t)> replace_callback);
    virtual void deprecated_register_patch(GameType type, uint64_t addr, std::function<void(uintptr_t)> replace_callback);

    virtual ConfigReader deprecated_create_config_reader(const char** names, size_t names_len);
    virtual ExtensionLogger* logger();
    virtual lua_State* lua();
};

class ModEngineExtensionConnectorV2 : public ModEngineExtensionConnectorV1 {

    int connector_version() const override {
        return 2;
    }

public:
    ModEngineExtensionConnectorV2(ModEngine* mod_engine)
        :
        ModEngineExtensionConnectorV1(mod_engine)
    { }

    virtual void register_hook(GameType type, Hook<GenericFunction>* hook);
    virtual void register_patch(GameType type, const Patch& patch, void (*callback)(uintptr_t, void*), void* payload);
    virtual void register_scan(GameType type, const uint16_t* scan_pattern, int32_t num_symbols, void (*callback)(uintptr_t, void*), void* payload);

    // non virtual functions for built-in extensions

    void register_patch(GameType type, const Patch& patch, PatchFunction function);
    void register_scan(GameType type, ScanPattern pattern, ScanFunction function);

    virtual void register_acquire_hook(GameType type, Hook<GenericFunction>* hook);
    virtual void acquire_extension(ModEngineExtension* extension);

    virtual bool create_config_reader_v(const char** names, size_t names_len, ConfigReaderData& config_reader) const;

    inline ConfigReader create_config_reader(const char** names, size_t names_len) const {
        ConfigReaderData c;
        if (create_config_reader_v(names, names_len, c)) {
            return c;
        }
        throw std::runtime_error("TOML Error");
    }
};

using ModEngineExtensionConnector = ModEngineExtensionConnectorV2;

class ModEngineExtension {
public:
    ModEngineExtension(ModEngineExtensionConnector* connector)
        : m_ext_connector(connector)
    {
#ifdef MODENGINE_EXTERNAL
        auto sink = std::make_shared<detail::ExtensionLoggerSink>(connector->logger());
        auto logger = std::make_shared<spdlog::logger>("modengine", sink);
        spdlog::set_default_logger(logger);
#endif
    }

    ModEngineExtension(const ModEngineExtension&) = delete;

    virtual ~ModEngineExtension() { }

    virtual void on_attach() = 0;
    virtual void on_detach() = 0;
    virtual const char* id() const = 0;

protected:

    template <typename T>
    void register_hook(GameType type, Hook<T> *hook, const std::wstring& module_name, const std::string& function, T& detour) {
        auto mod = GetModuleHandleW(module_name.c_str());
        if (mod == nullptr) {
            return;
        }

        auto addr = (uintptr_t)GetProcAddress(mod, function.c_str());
        if (addr == 0) {
            return;
        }

        hook->original = (T*)addr;
        hook->replacement = &detour;

        m_ext_connector->register_hook(type, (Hook<GenericFunction>*)hook);
    }

    template <typename T>
    // TODO: ABI compatibility, std::shared_ptr
    void register_hook(GameType type, Hook<T> *hook, uintptr_t location, T& detour) {
        hook->original = reinterpret_cast<T*>(location);
        hook->replacement = &detour;

        m_ext_connector->register_hook(type, (Hook<GenericFunction>*) hook);
    }

    template <typename T>
    void register_hook(GameType type, Hook<T> *hook) {
        m_ext_connector->register_hook(type, (Hook<GenericFunction>*)hook);
    }

private:
    void register_scanned_hook(GameType type, Hook<GenericFunction>* hook, const ScanPattern &signature, int64_t offset, HookScanMode mode);
    void register_scanned_patch(GameType type, const ScanPattern &signature, int64_t offset, PatchFunction function, uint16_t patch_size, PatchMemoryType patch_mem_type);

protected:

    inline void register_scan(GameType type, const ScanPattern& signature, ScanFunction function) {
        m_ext_connector->register_scan(type, signature, function);
    }

    template <typename T>
    void register_hook(GameType type, Hook<T> *hook, const ScanPattern &signature, int64_t offset, T& detour, HookScanMode mode) {
        hook->replacement = &detour;

        register_scanned_hook(type, (Hook<GenericFunction>*)hook, signature, offset, mode);
    }

    inline void register_patch(GameType type, uint64_t addr, PatchFunction function, uint16_t patch_size, PatchMemoryType patch_mem_type) {
        m_ext_connector->register_patch(type, Patch { addr, patch_size, patch_mem_type }, function.callback, function.payload);
    }

    inline void register_patch(GameType type, const ScanPattern& signature, int64_t offset, PatchFunction function, uint16_t patch_size, PatchMemoryType patch_mem_type) {
        register_scanned_patch(type, signature, offset, std::move(function), patch_size, patch_mem_type);
    }

    template <ConfigObject T>
    std::optional<T> get_config() {
        std::array<const char*, 2> keys = { "extension", id() };

        return m_ext_connector->create_config_reader(keys.data(), keys.size()).read_config_object<T>({});
    };

    auto get_config_reader() {
        std::array<const char*, 1> keys = { "" };

        return m_ext_connector->create_config_reader(keys.data(), 0);
    }


    inline sol::state_view lua() {
        return sol::state_view(m_ext_connector->lua());
    }

private:
    ModEngineExtensionConnector* m_ext_connector;
};
}
