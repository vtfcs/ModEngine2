
#include <bit>
#include <array>

#include "memory_tweaks_extension.h"
#include "modengine/util/hex_string.h"


namespace modengine::ext {

uint64_t AllocationLimitLookupDS3(uint32_t table_index, wchar_t* pool_name, uint64_t fallback);
uint64_t AllocationLimitLookupSekiro(uint32_t table_index, wchar_t* pool_name, uint64_t fallback);

static auto hooked_AllocationLimitLookup_ds3 = Hook<decltype(AllocationLimitLookupDS3)>();
static auto hooked_AllocationLimitLookup_sekiro = Hook<decltype(AllocationLimitLookupSekiro)>();

static std::vector<std::pair<std::wstring, uint64_t>> allocation_limits {};


static uint64_t AllocationLimitSecondaryLookup(wchar_t* pool_name, uint64_t orig_size) {
    if (auto iter = std::find_if(allocation_limits.cbegin(), allocation_limits.cend(), [name = pool_name](const auto& item) {
            return item.first.compare(name) == 0;
        }); iter != allocation_limits.end()) {
        auto resize = iter->second;
        if (resize >= orig_size) {
            return resize;
        }
        spdlog::debug("Memory Pool size replacement {:#08x} is smaller than {:#08x} originally obtained - ignoring", resize, orig_size);
    }

    return orig_size;
}

uint64_t AllocationLimitLookupDS3(uint32_t table_index, wchar_t* pool_name, uint64_t fallback) {
    auto size = hooked_AllocationLimitLookup_ds3.original(table_index, pool_name, fallback);
    return AllocationLimitSecondaryLookup(pool_name, size);
}

uint64_t AllocationLimitLookupSekiro(uint32_t table_index, wchar_t* pool_name, uint64_t fallback) {
    auto size = hooked_AllocationLimitLookup_sekiro.original(table_index, pool_name, fallback);
    return AllocationLimitSecondaryLookup(pool_name, size);
}

using namespace util::scan_pattern_literals;

void MemoryTweaksExtension::on_attach() {
    // expected: base + 0xeac240
    const auto allocation_limit_lookup_ds3_aob = "48 89 5c 24 08 48 89 74 24 10 48 89 7c 24 18 49 8b c0 48 8b da 8b f9 45 33 db 4c 8d 15 ?? ?? ?? ?? 48 8d 35 ?? ?? ?? ?? 0f 1f 84 00 00 00 00 00 4d 8b 0a 4c 8b c3 4c 2b cb 0f 1f 80 00 00 00 00"_pattern;
    // expected: base + 0x115cc20
    const auto allocation_limit_lookup_sekiro_aob = "48 89 5c 24 08 48 89 74 24 10 48 89 7c 24 18 49 8b c0 8b f9 48 8b da 4c 8d 15 ?? ?? ?? ?? 45 33 db 48 8d 35 ?? ?? ?? ?? 0f 1f 84 00 00 00 00 00 4d 8b 0a 4c 8b c3 4c 2b cb 0f 1f 80 00 00 00 00"_pattern;

    if (const auto config = get_config<MemoryTweaksConfig>(); config) {
        allocation_limits = config->pools;
        register_hook(DS3, &hooked_AllocationLimitLookup_ds3, allocation_limit_lookup_ds3_aob, 0x0, AllocationLimitLookupDS3, SCAN_FUNCTION);
        register_hook(SEKIRO, &hooked_AllocationLimitLookup_sekiro, allocation_limit_lookup_sekiro_aob, 0x0, AllocationLimitLookupSekiro, SCAN_FUNCTION);
    }
}

void MemoryTweaksExtension::on_detach() {

}

}
