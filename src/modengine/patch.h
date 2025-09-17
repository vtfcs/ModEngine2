#pragma once

#include <spdlog/spdlog.h>
#include <string>
#include <functional>
#include <iterator>

#include "modengine/util/scan_pattern.h"

namespace modengine {


template <std::contiguous_iterator It>
std::function<void(uintptr_t)> replace_with(It first, It last) {
    using T = std::iter_value_t<It>;

    auto size = std::distance(first, last);
    auto input_ptr = new T[size];
    std::copy(first, last, input_ptr);

    return [input_ptr, size](auto addr) {
        T* ptr = (T*)addr;
        std::copy(input_ptr, input_ptr + size, ptr);

        delete[] input_ptr;
    };
}

template <typename T>
std::function<void(uintptr_t)> replace_with(std::initializer_list<T> input) {
    return replace_with(input.begin(), input.end());
}

std::function<void(uintptr_t)> replace_with(const std::string_view& input);

class Patch {
public:
    virtual bool apply() = 0;
    virtual ~Patch() { }
};

typedef enum {
    PATCH_MEM_CODE,
    PATCH_MEM_DATA
} PatchMemoryType;

class FixedPatch : public Patch {

public:
    FixedPatch(uintptr_t location, std::function<void(uintptr_t)> replacement_callback, uint16_t size, PatchMemoryType mem_type)
        : m_location(location)
        , m_replacement_callback(std::move(replacement_callback))
        , m_size(size)
        , m_mem_type(mem_type)
    { }

    bool apply() override;

private:
    uintptr_t m_location;
    std::function<void(uintptr_t)> m_replacement_callback;
    uint16_t m_size;
    PatchMemoryType m_mem_type;
};

class ScannedPatch : public Patch {
public:
    ScannedPatch(ScanPattern pattern, int64_t offset, std::function<void(uintptr_t)> replacement_callback, PatchMemoryType mem_type)
        : m_pattern(std::move(pattern))
        , m_offset(offset)
        , m_replacement_callback(std::move(replacement_callback))
        , m_mem_type(mem_type)
    { }

    ScannedPatch(ScanPattern pattern, std::function<void(uintptr_t)> replacement_callback, PatchMemoryType mem_type)
        : ScannedPatch(std::move(pattern), 0, std::move(replacement_callback), mem_type)
    { }

    bool apply() override;

private:
    ScanPattern m_pattern;
    int64_t m_offset;
    std::function<void(uintptr_t)> m_replacement_callback;
    PatchMemoryType m_mem_type;
};
}
