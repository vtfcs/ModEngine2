#pragma once

#include "modengine/mod_engine.h"
#include "modengine/extension.h"


namespace modengine::ext {

struct HoodiePatcherConfig {

    static constexpr int DEFAULT_MAX_HK_OBJECTS = 0x2000;

    int maximum_hk_objects;
    bool enable_debug_anim_speed_player;
    bool enable_debug_anim_speed_enemy;

    bool from_toml(ConfigReader& config)
    {
        maximum_hk_objects = config.read_config_option<int>({ "maximum_hk_objects" }).value_or(DEFAULT_MAX_HK_OBJECTS);
        enable_debug_anim_speed_player = config.read_config_option<bool>({ "enable_debug_anim_speed_player" }).value_or(false);
        enable_debug_anim_speed_enemy = config.read_config_option<bool>({ "enable_debug_anim_speed_enemy" }).value_or(false);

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

    void debug_anim_speed_patches(bool player, bool enemy);
};

}

