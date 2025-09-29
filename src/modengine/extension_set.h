#pragma once

#include <modengine/extension.h>

#include <map>
#include <memory>
#include <vector>

namespace modengine {

class ExtensionSet {
public:
    ExtensionSet(ModEngineExtensionConnector *connector) : m_connector(connector) {}

    void load_extensions(const std::vector<fs::path>& dlls, bool enumerate_modules);

    void attach_all(Settings& settings);
    void attach(const std::string& id);

    void detach_all();
    void detach(const std::string& id);

    void reload(const std::string& id);

    template <typename T>
    void register_builtin_extension() requires std::is_base_of_v<ModEngineExtension, T>
    {
        std::unique_ptr<ModEngineExtension> extension = std::make_unique<T>(m_connector);
        auto&& id = extension->id();
        m_extensions[id] = extension.get();
        m_owned_extension_container[id] = std::move(extension);
    }

    void acquire(ModEngineExtension* extension);

private:
    ModEngineExtensionConnector* m_connector;
    std::map<std::string, ModEngineExtension*> m_extensions;
    std::map<std::string, HMODULE> m_extension_modules;
    std::map<std::string, std::unique_ptr<ModEngineExtension>> m_owned_extension_container;


    enum LoadExtensionResult {
        LOAD_EXT_OK = 0,
        LOAD_EXT_NOINTERFACE,
        LOAD_EXT_FAILED
    };

    LoadExtensionResult load_extension(HMODULE module);
};

}
