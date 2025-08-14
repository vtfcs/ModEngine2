#pragma once

#include "modengine/mod_engine.h"
#include "modengine/extension.h"


namespace modengine::ext {

struct HoodiePatcherConfig {

    static constexpr int DEFAULT_MAX_HK_OBJECTS = 0x2000;

    int max_hk_objects;
    bool player_debug_anim_speed;
    bool enemy_debug_anim_speed;

    bool from_toml(ConfigReader& config)
    {
        max_hk_objects = config.read_config_option<int>({ "max_hk_objects" }).value_or(DEFAULT_MAX_HK_OBJECTS);
        player_debug_anim_speed = config.read_config_option<bool>({ "player_debug_anim_speed" }).value_or(false);
        enemy_debug_anim_speed = config.read_config_option<bool>({ "enemy_debug_anim_speed" }).value_or(false);

        return true;
    }
};

class HoodiePatcherExtension : public ModEngineExtension {
public:
    HoodiePatcherExtension(ModEngineExtensionConnector* instance)
        : ModEngineExtension(instance)
    {
    }

private:
    void on_attach() override;
    void on_detach() override;

    const char* id() const override
    {
        return "hoodie_patcher";
    }
};

}

