#include "modengine/scripting/api.h"
#include "modengine/util/hex_string.h"

#include "modengine/patch.h"


extern HANDLE g_hProcess;

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

namespace scripting {

static constexpr DWORD PATCH_SIZE = 0x100;

static bool replace_at_(uintptr_t addr, std::function<void(uintptr_t)> replace_callback, uint16_t patch_size, PatchMemoryType mem_type) {
    return FixedPatch(addr, replace_callback, patch_size, mem_type).apply();
}

static bool replace_(const std::string_view& pattern, std::function<void(uintptr_t)> replace_callback, PatchMemoryType mem_type) {
    auto scan_pattern = ScanPattern { pattern.data(), {}, "" };
    return ScannedPatch(scan_pattern, 0, replace_callback, mem_type).apply();
}

void bind_patch_api(ModEngine* modengine, sol::state_view& lua) {
    lua.set_function("hexstring", [](std::string value) -> std::string {
        return util::hex_string(value.c_str());
    });

    lua.set_function("patch_at_address", [](uintptr_t addr, std::string replacement, int mem_type) -> bool {
        return replace_at_(addr, replace_with(replacement), (uint16_t)replacement.size(), (PatchMemoryType)(mem_type & 1));
    });

    lua.set_function("patch_with_pattern", [](std::string pattern, std::string replacement, int mem_type) -> bool {
        return replace_(pattern, replace_with(replacement), (PatchMemoryType)(mem_type & 1));
    });
}
}
}
