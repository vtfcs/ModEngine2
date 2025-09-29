#include "modengine/scripting/api.h"
#include "modengine/util/hex_string.h"
#include "modengine/util/platform.h"


namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

static auto replace_with(const std::string_view& s) {
    return replace_with(s.begin(), s.end());
}

namespace scripting {

static bool replace_at_(uintptr_t addr, PatchFunction function, uint16_t patch_size, PatchMemoryType mem_type) {
    util::patch_memory((void*)addr, (void(*)(void*, void*))function.callback, function.payload, patch_size, mem_type == PATCH_MEM_CODE);
    return true;
}

static bool replace_(const std::string_view& pattern, PatchFunction function, uint16_t patch_size, PatchMemoryType mem_type) {
    auto view = std::span<const uint8_t>((const uint8_t*)pattern.data(), pattern.length());
    auto loc = memory_scanner_global->find(view);
    if (!loc) {
        function.discard();
        return false;
    }
    util::patch_memory((void*)loc->first, (void(*)(void*, void*))function.callback, function.payload, patch_size, mem_type == PATCH_MEM_CODE);
    return true;
}

void bind_patch_api(ModEngine* modengine, sol::state_view& lua) {
    lua.set_function("hexstring", [](std::string value) -> std::string {
        return util::hex_string(value.c_str());
    });

    lua.set_function("patch_at_address", [](uintptr_t addr, std::string replacement, int mem_type) -> bool {
        return replace_at_(addr, replace_with(replacement), (uint16_t)replacement.size(), (PatchMemoryType)mem_type);
    });

    lua.set_function("patch_with_pattern", [](std::string pattern, std::string replacement, int mem_type) -> bool {
        return replace_(pattern, replace_with(replacement), (uint16_t)replacement.size(), (PatchMemoryType)mem_type);
    });
}
}
}
