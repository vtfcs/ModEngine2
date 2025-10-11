#pragma once

#include "modengine/mod_engine.h"
#include "modengine/extension.h"


namespace modengine::ext {

struct MemoryTweaksConfig {

    std::vector<std::pair<std::wstring, uint64_t>> pools;

    bool from_toml(ConfigReader& config) {
        pools = config.read_config_option_combinations<std::pair<std::wstring, uint64_t>>({ "pools" });
        return true;
    }
};

class MemoryTweaksExtension : public ModEngineExtension {
public:
    MemoryTweaksExtension(ModEngineExtensionConnector* instance)
        : ModEngineExtension(instance)
    {}

private:
    void on_attach() override;
    void on_detach() override;

    const char* id() const override {
        return "memory_tweaks";
    }
};

}

