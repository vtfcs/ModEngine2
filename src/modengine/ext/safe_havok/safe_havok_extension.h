#pragma once

#include "modengine/mod_engine.h"
#include "modengine/extension.h"


namespace modengine::ext {

struct SafeHavokConfig {

    bool hand_index_bounds_check;

    bool from_toml(ConfigReader& config)
    {
		hand_index_bounds_check = config.read_config_option<bool>({ "hand_index_bounds_check" }).value_or(false);

        return true;
    }
};

class SafeHavokExtension : public ModEngineExtension {
public:
    SafeHavokExtension(ModEngineExtensionConnector* instance)
        : ModEngineExtension(instance)
    {
    }

private:
    void on_attach() override;
    void on_detach() override;

    const char* id() const override {
        return "safe_havok";
    }
};

}

