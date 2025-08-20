
#include <Windows.h>
#include <spdlog/spdlog.h>

#include "patch.h"

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

bool ScannedPatch::apply() {
    auto loc = memory_scanner_global->find(m_pattern);

    spdlog::debug("Applying patch with signature {}", m_pattern.signature);

    if (!loc) {
        spdlog::error("Could not find pattern {}", m_pattern.signature);
        return false;
    }

    spdlog::debug("Found address at 0x{0:08x}", loc->first + m_offset);

    m_replacement_callback(loc->first + m_offset);
    return true;
}

bool FixedPatch::apply() {

    spdlog::debug("Applying patch at address 0x{0:08x}", m_location);

    DWORD original_protection;

    if (!VirtualProtect((void*)m_location, 0x1000 /* PAGE_SIZE */, PAGE_EXECUTE_READWRITE, &original_protection)) {
        throw std::runtime_error("Unable to change process memory protection flags");
    }

    m_replacement_callback(m_location);
    VirtualProtect((void*)m_location, 0x1000, original_protection, &original_protection);

    return true;
}

std::function<void(uintptr_t)> replace_with(const std::string_view& input) {
    return replace_with(input.cbegin(), input.cend());
}
}
