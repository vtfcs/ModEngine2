
#include <Windows.h>
#include <spdlog/spdlog.h>

#include "patch.h"
#include "modengine/util/memory_scanner.h"


extern HANDLE g_hProcess;

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

bool ScannedPatch::apply() {

    spdlog::debug("Searching for memory pattern {}", m_pattern.signature);

    uintptr_t addr = 0;
    SIZE_T patch_region_size = 0;

    {
        auto loc = memory_scanner_global->find(m_pattern);

        if (!loc) {
            spdlog::error("Could not find pattern {}", m_pattern.signature);
            return false;
        }

        addr = loc->first + m_offset;
        patch_region_size = loc->second.size();

        spdlog::debug("Found address at 0x{0:08x}", addr);
        spdlog::debug("Applying patch at address 0x{:08x}", addr);

        m_replacement_callback(addr);
    }

    if (m_mem_type == PATCH_MEM_CODE) {
        FlushInstructionCache(g_hProcess, (void*)addr, patch_region_size);
    }

    return true;
}

bool FixedPatch::apply() {

    spdlog::debug("Applying patch at address 0x{0:08x}", m_location);

    DWORD original_protection;

    if (!VirtualProtect((void*)m_location, m_size, PAGE_EXECUTE_READWRITE, &original_protection)) {
        throw std::runtime_error("Unable to change process memory protection flags");
    }

    m_replacement_callback(m_location);
    VirtualProtect((void*)m_location, m_size, original_protection, &original_protection);

    if (m_mem_type == PATCH_MEM_CODE) {
        FlushInstructionCache(g_hProcess, (void*)m_location, m_size);
    }

    return true;
}

std::function<void(uintptr_t)> replace_with(const std::string_view& input) {
    return replace_with(input.cbegin(), input.cend());
}
}
