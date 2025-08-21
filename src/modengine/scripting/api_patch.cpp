#include "modengine/scripting/api.h"
#include "modengine/util/hex_string.h"


extern HANDLE g_hProcess;

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

namespace scripting {

static constexpr DWORD PATCH_SIZE = 0x100;

static bool replace_at_(uintptr_t addr, std::function<void(uintptr_t)> replace_callback, uint16_t patch_size, PatchMemoryType mem_type) {
    DWORD original_protection;

    if (!VirtualProtect((void*)addr, patch_size, PAGE_EXECUTE_READWRITE, &original_protection)) {
        throw std::runtime_error("Unable to change process memory protection flags");
    }

    replace_callback(addr);
    VirtualProtect((void*)addr, patch_size, original_protection, &original_protection);

    if (mem_type == PATCH_MEM_CODE) {
        FlushInstructionCache(g_hProcess, (void*)addr, patch_size);
    }

    return true;
}

static bool replace_(const std::string_view& pattern, std::function<void(uintptr_t)> replace_callback, PatchMemoryType mem_type) {

    uintptr_t addr = 0;
    SIZE_T region_size = 0;

    {
        auto loc = memory_scanner_global->find(pattern);
        if (!loc) {
            return false;
        }

        addr = loc->first;
        region_size = loc->second.size();

        replace_callback(addr);
    }

    if (mem_type == PATCH_MEM_CODE) {
        FlushInstructionCache(g_hProcess, (void*)addr, region_size);
    }

    return true;
}

void bind_patch_api(ModEngine* modengine, sol::state_view& lua)
{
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
