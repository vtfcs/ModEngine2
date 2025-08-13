#pragma once

#include <functional>
#include <algorithm>
#include <execution>
#include <optional>
#include <string>
#include <vector>
#include <exception>

#include <windows.h>
#include <MINT.h>

namespace modengine {

struct ScanPattern {
    std::string pattern;
    std::vector<short> wildcards;
    std::string signature;
};

class MemoryScanner {
public:
    struct MemoryScannerRegion {
    private:
        PVOID m_base_address;
        SIZE_T m_region_size;
        DWORD m_original_protection;

        bool active_; // special member for RAII (this class does not represent a regular resource)

    public:
        MemoryScannerRegion(const MEMORY_BASIC_INFORMATION& info) {
            m_base_address = info.BaseAddress;
            m_region_size = info.RegionSize;
            m_original_protection = info.AllocationProtect;

            active_ = true;

            if (!VirtualProtect(m_base_address, m_region_size, PAGE_EXECUTE_READWRITE, &m_original_protection)) {
                throw std::runtime_error("Unable to change process memory protection flags");
            }
        }

        MemoryScannerRegion(MemoryScannerRegion&& other) noexcept {
            m_base_address = other.m_base_address;
            m_region_size = other.m_region_size;
            m_original_protection = other.m_original_protection;

            active_ = true;
            other.active_ = false;
        }

        ~MemoryScannerRegion() {
            if (active_) {
                DWORD prot;
                (void)VirtualProtect(m_base_address, m_region_size, m_original_protection, &prot);
            }
            active_ = false;
        }

        std::string_view view() const {
            return std::string_view { reinterpret_cast<char*>(m_base_address), m_region_size };
        }
    };

    MemoryScanner(HMODULE base)
    {
        const auto image = RtlImageNtHeader(base);
        const auto start = reinterpret_cast<uintptr_t>(base);
        const auto end = start + image->OptionalHeader.SizeOfImage;

        HANDLE process = GetCurrentProcess();
        MEMORY_BASIC_INFORMATION info;

        for (uintptr_t next = 0; VirtualQueryEx(process, (void*)next, &info, sizeof(info)) == sizeof(info); next += info.RegionSize) {
            if (info.State == MEM_COMMIT) {
                info.BaseAddress = (void*)next;

                if (next >= start && next + info.RegionSize <= end) {
                    m_memory_regions.push_back(info);
                }
            }
        }
    }

    MemoryScanner()
        : MemoryScanner((HMODULE)NtCurrentPeb()->ImageBaseAddress)
    {
    }

    std::optional<std::pair<uintptr_t, MemoryScannerRegion>> find(const std::string_view& pattern) const
    {
        for (const auto& region_info : m_memory_regions) {
            auto region = MemoryScannerRegion { region_info };
            const auto region_view = region.view();
            const auto iter = std::search(std::execution::par, region_view.begin(), region_view.end(), pattern.begin(), pattern.end());

            if (iter != region_view.end()) {
                return std::make_pair(reinterpret_cast<uintptr_t>(&(*iter)), std::move(region));
            }
        }

        return std::nullopt;
    }

    std::optional<std::pair<uintptr_t, MemoryScannerRegion>> find(const std::string_view& pattern, const std::vector<short>& wildcards) const
    {
        // Fairly naive scanner for now. A regex based scanner would probably be faster down the line
        for (const auto& region_info : m_memory_regions) {
            auto region = MemoryScannerRegion { region_info };
            const auto region_view = region.view();
            std::string_view pattern_view = pattern;
            for (int i = 0; i < region_view.length() - pattern_view.length(); i++) {
                bool found = true;
                int wildcard_index = 0;
                size_t wildcard_length = wildcards.size();
                for (int j = 0; j < pattern_view.length(); j++) {
                    if (region_view[i + j] != pattern_view[j]) {
                        if (wildcard_index < wildcard_length && wildcards[wildcard_index] == j) {
                            wildcard_index++;
                            continue;
                        }
                        found = false;
                        break;
                    }
                }
                if (found) {
                    return std::make_pair(reinterpret_cast<uintptr_t>(&(region_view[i])), std::move(region));
                }
            }
        }

        return std::nullopt;
    }

    std::optional<std::pair<uintptr_t, MemoryScannerRegion>> find(const ScanPattern& pattern) const {
        bool use_wildcards = pattern.wildcards.size() != 0;
        return use_wildcards ? find(pattern.pattern, pattern.wildcards) : find(pattern.pattern);
    }

    #if 0
    bool replace_at(uintptr_t location, std::function<void(uintptr_t)> replace_callback)
    {
        DWORD original_protection;

        if (!VirtualProtect((void*)location, 0x1000 /* PAGE_SIZE */, PAGE_EXECUTE_READWRITE, &original_protection)) {
            throw std::runtime_error("Unable to change process memory protection flags");
        }

        replace_callback(location);
        VirtualProtect((void*)location, 0x1000, original_protection, &original_protection);

        return true;
    }

    bool replace(const std::string_view& pattern, std::function<void(uintptr_t)> replace_callback) {
        auto loc = find(pattern);
        if (!loc) {
            return false;
        }

        replace_callback(loc->first);
        return true;
    }

    bool replace(const ScanPattern& pattern, std::function<void(uintptr_t)> replace_callback) {
        auto loc = find(pattern);
        if (!loc) {
            return false;
        }

        replace_callback(loc->first);
        return true;
    }

    bool replace(const ScanPattern& pattern, int64_t offset, std::function<void(uintptr_t)> replace_callback) {
        auto loc = find(pattern);
        if (!loc) {
            return false;
        }

        replace_callback(loc->first + offset);
        return true;
    }
    #endif

private:
    std::vector<MEMORY_BASIC_INFORMATION> m_memory_regions;
};

}