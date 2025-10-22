
#include <bit>
#include <array>

#include "hoodie_patcher_extension.h"
#include "modengine/util/hex_string.h"
#include "modengine/util/platform.h"


namespace modengine::ext {

using namespace util::scan_pattern_literals;

void HoodiePatcherExtension::debug_anim_speed_patches(bool player, bool enemy) {
    if (!(player || enemy))
        return;

    // expected: base + 0x8e1680
    const auto worldcharmandbg_set_aob = "48 8b c4 55 41 56 41 57 48 8d 68 a1 48 81 ec 00 01 00 00 48 c7 45 a7 fe ff ff ff 48 89 58 10 48 89 70 18 48 89 78 20 0f 29 70 d8 0f 29 78 c8 44 0f 29 40 b8 44 0f 29 48 a8 44 0f 29 50 98 44 0f 29 58 88 48 8b 05 ?? ?? ?? ?? 48 33 c4 48 89 45 df 48 8b f1 48 8b 05 ?? ?? ?? ?? 48 85 c0 75 26 4c 8d 0d"_pattern;

    auto payload = new std::tuple(this, player, enemy);

    using ArgsPtr = decltype(payload);

    auto callback = +[](uintptr_t addr, void* p) {
        auto args_ptr = reinterpret_cast<ArgsPtr>(p);

        if (addr) {
            constexpr auto READ_ENEMY_SPEED_INST_OFFSET = 0x7aa;
            constexpr auto READ_PLAYER_SPEED_INST_OFFSET = 0x93a;
            constexpr auto MOV_OPCODE_LENGTH = 3;

            auto& [ext, ply, enm] = *args_ptr;

            if (ply) {
                const auto final_addr = util::get_instruction_relative_address(addr + READ_PLAYER_SPEED_INST_OFFSET, MOV_OPCODE_LENGTH);
                ext->register_patch(ALL, final_addr, replace_with_const<(uint8_t)0x01>(), 0x1, PATCH_MEM_DATA);
            }

            if (enm) {
                const auto final_addr = util::get_instruction_relative_address(addr + READ_ENEMY_SPEED_INST_OFFSET, MOV_OPCODE_LENGTH);
                ext->register_patch(ALL, final_addr, replace_with_const<(uint8_t)0x01>(), 0x1, PATCH_MEM_DATA);
            }
        }

        delete args_ptr;
    };

    register_scan(DS3, worldcharmandbg_set_aob, ScanFunction { callback, (void*)payload });
}


void HoodiePatcherExtension::on_attach()
{
    // expected: base + 0xF17A21
    const auto read_max_hkobjects_aob = "b9 00 20 00 00 b8 00 08 00 00 84 d2 44 89 47 50 0f 45 c1 89 47 4c 8b 0d ?? ?? ?? ?? ff 15"_pattern;

    if (const auto config = get_config<HoodiePatcherConfig>(); config) {

        int mhko = config->maximum_hk_objects;

        if (mhko != HoodiePatcherConfig::DEFAULT_MAX_HK_OBJECTS) {

            auto buf = std::bit_cast<std::array<uint8_t, sizeof(mhko)>>(mhko);

            register_patch(DS3, read_max_hkobjects_aob, 0x01, replace_with(buf), 0x04, PATCH_MEM_CODE);
        }

        debug_anim_speed_patches(config->enable_debug_anim_speed_player, config->enable_debug_anim_speed_enemy);
    }
}

void HoodiePatcherExtension::on_detach() {

}

}
