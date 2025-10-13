#include <bit>
#include <array>

#include "safe_havok_extension.h"
#include "modengine/util/hex_string.h"
#include "modengine/util/platform.h"
#include "hkb_hand_ik_controls_modifier.h"


namespace modengine::ext {

static auto hooked_hkbHandIkControls_modify = Hook<decltype(detail::hkbHandIkControlsModifierUtils::modifyInternal)>();

using namespace util::scan_pattern_literals;

void SafeHavokExtension::on_attach() {

    // expected: base + 0x10cc7a0
    const auto hand_ik_controls_modify_aob = "48 89 5c 24 08 48 89 7c 24 10 4c 63 59 60 48 8b da 48 8b f9 4d 85 db 0f 8e e8 00 00 00 45 33 c0 0f 57 d2 48 8b 4f 58 41 8b 44 08 60 83 c0 06 41 80 7c 08 64 00"_pattern;

    if (const auto config = get_config<SafeHavokConfig>(); config) {
        if (config->hand_index_bounds_check) {
            register_hook(DS3, &hooked_hkbHandIkControls_modify, hand_ik_controls_modify_aob, 0x0,
                detail::hkbHandIkControlsModifierUtils::modifyInternal, SCAN_FUNCTION);
        }
    }
}

void SafeHavokExtension::on_detach() {

}

}
