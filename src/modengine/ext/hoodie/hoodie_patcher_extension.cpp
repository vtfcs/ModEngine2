
#include <bit>
#include <array>

#include "hoodie_patcher_extension.h"
#include "modengine/util/hex_string.h"
#include "modengine/util/platform.h"


namespace modengine::ext {

void HoodiePatcherExtension::on_attach()
{
    // expected: base + 0xF17A21
    const auto read_max_hkobjects_aob = "b9 00 20 00 00 b8 00 08 00 00 84 d2 44 89 47 50 0f 45 c1 89 47 4c 8b 0d ?? ?? ?? ?? ff 15"_aob;
    constexpr ptrdiff_t HARD_OFFSET_ENABLE_DEBUG_ANIM_SPEED_PLAYER = 0x477FEB1;
    constexpr ptrdiff_t HARD_OFFSET_ENABLE_DEBUG_ANIM_SPEED_ENEMY = 0x477FEAD;

    const auto config = get_config<HoodiePatcherConfig>();

    int mhko = config.maximum_hk_objects;

    if (mhko != HoodiePatcherConfig::DEFAULT_MAX_HK_OBJECTS) {

        auto buf = std::bit_cast<std::array<uint8_t, sizeof(mhko)>>(mhko);

        register_patch(DS3, read_max_hkobjects_aob, 0x01, replace_with(buf.begin(), buf.end()), 0x04, PATCH_MEM_CODE);
    }

    if (config.enable_debug_anim_speed_player)
        register_patch(DS3, util::rva2addr(HARD_OFFSET_ENABLE_DEBUG_ANIM_SPEED_PLAYER), replace_with_const<uint8_t, 0x01>(), 1, PATCH_MEM_DATA);

    if (config.enable_debug_anim_speed_enemy)
        register_patch(DS3, util::rva2addr(HARD_OFFSET_ENABLE_DEBUG_ANIM_SPEED_ENEMY), replace_with_const<uint8_t, 0x01>(), 1, PATCH_MEM_DATA);
}

void HoodiePatcherExtension::on_detach() {

}

}
