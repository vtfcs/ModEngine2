#pragma once

#include <array>
#include <functional>
#include <iterator>


namespace modengine {

struct PatchFunction {
    // First argument is 0 if patch shall be discarded
    void (*callback)(uintptr_t, void*);
    void* payload;

    void operator() (uintptr_t addr) const {
        (*callback)(addr, payload);
    }

    void discard() const {
        (*callback)(0, payload);
    };
};

template <typename T, T ... values>
inline auto replace_with_const_sequence() {
    auto callback = +[](uintptr_t addr, void*) {
        if (addr) {
            const auto arr = std::array { std::forward<T>(values)... };
            std::memcpy((void*)addr, arr.data(), sizeof(T) * arr.size());
        }
    };

    return PatchFunction { callback, nullptr };
}

template <auto value>
inline auto replace_with_const() {
    auto callback = +[](uintptr_t addr, void*) {
        if (addr) {
            auto val = value;
            std::memcpy((void*)addr, &val, sizeof(val));
        }
    };

    return PatchFunction { callback, nullptr };
}

template <typename T>
inline auto replace_with(T&& value) {
    using ValT = std::remove_cvref_t<T>;
    auto payload = new ValT(std::forward<T>(value));

    using ValPtr = decltype(payload);

    auto callback = +[](uintptr_t addr, void* p) {
        auto val_ptr = reinterpret_cast<ValPtr>(p);

        if (addr) {
            std::memcpy((void*)addr, val_ptr, sizeof(T));
        }

        delete val_ptr;
    };

    return PatchFunction { callback, (void*)payload };
}

template <std::contiguous_iterator It>
inline auto replace_with(It first, It last) {
    using T = std::iter_value_t<It>;

    auto size = std::distance(first, last);
    auto input_ptr = new T[size];
    std::copy(first, last, input_ptr);
    
    auto payload = new std::pair(input_ptr, size);
    using DynArrayPtr = decltype(payload);

    auto callback = +[](uintptr_t addr, void* p) {
        auto dyn_array_ptr = reinterpret_cast<DynArrayPtr>(p);

        if (addr) {
            std::memcpy((void*)addr, dyn_array_ptr->first, sizeof(T) * dyn_array_ptr->second);
        }

        delete[] dyn_array_ptr->first;
        delete dyn_array_ptr;
    };

    return PatchFunction { callback, (void*)payload };
}

template <typename T>
inline auto replace_with(std::initializer_list<T> input) {
    return replace_with(input.begin(), input.end());
}

inline auto replace_with_str(const std::string_view& str) {
    return replace_with(str.begin(), str.end());
}


enum PatchMemoryType : int32_t {
    PATCH_MEM_DATA,
    PATCH_MEM_CODE
};

struct Patch {
    uintptr_t m_location;
    int32_t m_size;
    PatchMemoryType m_type;
};

template <void (&function)(uintptr_t)>
struct LightPatchFunction {
    operator PatchFunction() const noexcept {
        auto f = +[](uintptr_t addr, void*) {
            if (addr) {
                function(addr);
            }
        };

        return PatchFunction { f, nullptr };
    }
};

}
