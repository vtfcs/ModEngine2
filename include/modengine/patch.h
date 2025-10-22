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

template <std::invocable<uintptr_t> F>
    requires std::is_void_v<std::invoke_result_t<F, uintptr_t>>
inline auto make_patch_function(F&& func) {
    using C = std::decay_t<F>;

    PatchFunction res{};

    if constexpr (sizeof(C) <= sizeof(res.payload) && alignof(C) <= alignof(decltype(res.payload)) && std::is_trivially_copyable_v<C>) {
        // this is probably not standard compliant lol
        res.payload = nullptr;
        new (&res.payload) C(std::forward<F>(func));
        res.callback = +[](uintptr_t addr, void* p) {
            uint8_t callable[sizeof(p)] = { 0 };
            std::memcpy(&callable[0], &p, sizeof(p));
            auto callable_ptr = reinterpret_cast<C*>(&callable[0]);
            if (addr) {
                std::invoke(*callable_ptr, addr);
            }
            std::destroy_at(callable_ptr);
        };
    }
    else {
        res.payload = new C(std::forward<F>(func));
        res.callback = +[](uintptr_t addr, void* p) {
            auto callable_ptr = reinterpret_cast<C*>(p);
            if (addr) {
                std::invoke(*callable_ptr, addr);
            }
            delete callable_ptr;
        };
    }

    return res;
}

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
            constexpr auto val = value;
            std::memcpy((void*)addr, &val, sizeof(val));
        }
    };

    return PatchFunction { callback, nullptr };
}

template <typename T>
inline auto replace_with(T&& value) {
    return make_patch_function([val = std::forward<T>(value)](uintptr_t addr) {
        std::memcpy((void*)addr, &val, sizeof(val));
    });
}

template <std::contiguous_iterator It>
inline auto replace_with(It first, It last) {
    using T = std::iter_value_t<It>;

    auto size = std::distance(first, last);
    auto input_ptr = new T[size];
    std::copy(first, last, input_ptr);
    
    return make_patch_function([input = std::unique_ptr<T[]>(input_ptr), sz = size](uintptr_t addr) {
        std::memcpy((void*)addr, input.get(), sizeof(T) * sz);
    });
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
