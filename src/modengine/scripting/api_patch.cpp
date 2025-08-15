#include "modengine/scripting/api.h"
#include "modengine/util/hex_string.h"

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

namespace scripting {

static bool replace_at_(uintptr_t addr, std::function<void(uintptr_t)> replace_callback)
{
    DWORD original_protection;

    if (!VirtualProtect((void*)addr, 0x1000 /* PAGE_SIZE */, PAGE_EXECUTE_READWRITE, &original_protection)) {
        throw std::runtime_error("Unable to change process memory protection flags");
    }

    replace_callback(addr);
    VirtualProtect((void*)addr, 0x1000, original_protection, &original_protection);

    return true;
}

static bool replace_(const MemoryScanner& scanner, const std::string_view& pattern, std::function<void(uintptr_t)> replace_callback)
{
    auto loc = scanner.find(pattern);
    if (!loc) {
        return false;
    }

    replace_callback(loc->first);
    return true;
}

void bind_patch_api(ModEngine* modengine, sol::state_view& lua)
{
    lua.set_function("hexstring", [](std::string value) -> std::string {
        return util::hex_string(value.c_str());
    });

    lua.set_function("patch_at_address", [](uintptr_t addr, std::string replacement) -> bool {
        return replace_at_(addr, replace_with(replacement.c_str()));
    });

    lua.set_function("patch_with_pattern", [](std::string pattern, std::string replacement) -> bool {
        return replace_(*memory_scanner_global, pattern, replace_with(replacement.c_str()));
    });
}
}
}
