#include "mod_loader_extension.h"
#include "archive_file_overrides.h"
#include "wwise_file_overrides.h"

#include "modengine/util/hex_string.h"
#include "modengine/util/platform.h"

#include <spdlog/spdlog.h>

using namespace spdlog;
namespace fs = std::filesystem;

namespace modengine::ext {

static fs::path primary_mod_path(const Settings& settings) {
    return settings.modengine_local_path();
}

static std::vector<fs::path> secondary_mod_paths(const Settings& settings) {
    return {
        settings.game_path(),
        settings.modengine_install_path(),
    };
}

std::optional<fs::path> ModLoaderExtension::resolve_mod_path(const ModInfo& mod)
{
    auto mod_path = fs::path(mod.location);
    if (mod_path.is_absolute() && fs::exists(mod_path)) {
        return mod_path;
    }

    const auto res_mod_path = primary_mod_path(mod_engine_global->get_settings()) / mod_path;

    if (fs::exists(res_mod_path)) {
        return res_mod_path;
    }

    return std::nullopt;
}

using namespace util::scan_pattern_literals;

void ModLoaderExtension::on_attach()
{
    // expected: base + 0xe22a95
    const auto loose_params_aob_1 = "74 68 48 8b cf 48 89 5c 24 30 e8 ?? ?? ?? ?? 4c 8b 07 33 d2 48 8b cf 48 8b d8 41 ff 50 08 4c 8b 03 48 8b d7 48 8b cb 41 ff 50 68"_pattern;
    // expected: base + 0x8ff999
    const auto loose_params_aob_2 = "0f 85 c5 00 00 00 48 8d 4c 24 28 e8 ?? ?? ?? ?? 48 8b f8 48 83 78 18 08 72 03 48 8b 38 48 8b 0d ?? ?? ?? ?? 48 85 c9 75 26"_pattern;
    // expected: base + 0xea1b83
    const auto loose_params_aob_3 = "e8 ?? ?? ?? ?? 90 e9 ?? ?? ?? ?? 48 8b 95 80 00 00 00 48 8b 0d ?? ?? ?? ?? 48 89 0c c2 8b 45 04 83 f8 ff e9 ?? ?? ?? ?? 48 8b 45 10"_pattern;
    
    // expected: base + 0x7d660
    // aob contains fixed jump address
    const auto virtual_to_archive_path_ds3_aob = "40 53 55 56 41 54 41 56 48 83 EC 20 49 8B E8 4C 8B 41 10 4D 8B F1 48 8B F2 48 8B D9 4C 3B C2 0F 82 ?? ?? ?? ?? 49 8B 41 10 4C 8B 64 24 70 49 3B C4 0F 82"_pattern;
    const auto virtual_to_archive_path_sekiro_aob = "40 55 56 41 54 41 55 48 83 EC 28 4D 8B E0 4D 8B E9 4C 8B 41 18 48 8B F2 48 8B E9 4C 3B C2 0F 82 ?? ?? ?? ?? 49 8B 41 18 4C 89 74 24 68 4C 8B 74 24 70 49 3B C6 0F 82"_pattern;
    const auto virtual_to_archive_path_er_aob = "49 8b cf e8 ?? ?? ?? ?? 48 83 7b 20 08 48 8d 4b 08 72 03 48 8b 09 4c 8b 4b 18 41 b8 05 00 00 00 4d 3b c8"_pattern;
    const auto virtual_to_archive_path_ac6_aob = "49 8b cf e8 ?? ?? ?? ?? 48 83 7b 20 08 48 8d 4b 08 72 03 48 8b 09 4c 8b 4b 18 41 b8 05 00 00 00 4d 3b c8"_pattern;
    
    const auto ak_file_location_resolver_open_aob = "4c 89 74 24 28 48 8b 84 24 90 00 00 00 48 89 44 24 20 4c 8b ce 45 8b c4 49 8b d7 48 8b cd e8 ?? ?? ?? ?? 8b d8"_pattern;


    const auto config = get_config<ModLoaderConfig>();

    if (config && config->load_loose_params) {
        register_patch(DS3, loose_params_aob_1, 0, replace_with_const_sequence<uint8_t, 0xEB>(), 1, PATCH_MEM_CODE);
        register_patch(DS3, loose_params_aob_2, 0, replace_with_const_sequence<uint8_t, 0x0F, 0x84>(), 2, PATCH_MEM_CODE);
        register_patch(DS3, loose_params_aob_3, 0, replace_with_const_sequence<uint8_t, 0x90, 0x90, 0x90, 0x90, 0x90>(), 5, PATCH_MEM_CODE);
    }

    const auto kernel32_path = util::system_directory() / "kernel32.dll";

    register_hook(ALL, &hooked_CreateFileW, kernel32_path.wstring(), "CreateFileW", tCreateFileW);
    register_hook(DS3, &hooked_virtual_to_archive_path_ds3, virtual_to_archive_path_ds3_aob, 0x0, virtual_to_archive_path_ds3, SCAN_FUNCTION);
    register_hook(SEKIRO, &hooked_virtual_to_archive_path_sekiro, virtual_to_archive_path_sekiro_aob, 0x0, virtual_to_archive_path_sekiro, SCAN_FUNCTION);
    register_hook(ELDEN_RING, &hooked_virtual_to_archive_path_eldenring, virtual_to_archive_path_er_aob, 0x3, virtual_to_archive_path_eldenring, SCAN_CALL_INST);
    register_hook(ARMORED_CORE_6, &hooked_virtual_to_archive_path_eldenring, virtual_to_archive_path_ac6_aob, 0x3, virtual_to_archive_path_eldenring, SCAN_CALL_INST);
    register_hook(ELDEN_RING, &hooked_ak_file_location_resolver_open, ak_file_location_resolver_open_aob, 0x1E, ak_file_location_resolver_open, SCAN_CALL_INST);
    register_hook(ARMORED_CORE_6, &hooked_ak_file_location_resolver_open, ak_file_location_resolver_open_aob, 0x1E, ak_file_location_resolver_open, SCAN_CALL_INST);

    if (config) {
        for (const auto& mod : config->mods) {
            if (!mod.enabled) {
                continue;
            }

            info(L"Installing mod location {}", mod.location);

            auto mod_path = resolve_mod_path(mod);
            if (mod_path) {
                info(L"Resolved mod path to {}", mod_path->wstring());
                hooked_file_roots.push_back(mod_path->wstring());
            } else {
                warn(L"Unable to resolve mod path");
            }
        }
    }
}

void ModLoaderExtension::on_detach() {

}

}
