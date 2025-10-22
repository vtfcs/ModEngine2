#pragma once

#include <vector>
#include <span>
#include <algorithm>
#include <execution>


namespace modengine {

struct ScanPattern {
    std::vector<uint16_t> pattern;

    constexpr ScanPattern() = default;
    constexpr ScanPattern(const uint16_t* symbols, int32_t num_symbols)
        : pattern(symbols, symbols + num_symbols)
    { }
    constexpr ScanPattern(std::vector<uint16_t> pt)
        : pattern(std::move(pt))
    { }

    auto search(const std::span<const uint8_t>& region_view) const {
        return std::search(std::execution::par, region_view.begin(), region_view.end(), pattern.begin(), pattern.end(),
            [](const uint8_t& byte, const uint16_t& symbol) {
                const uint16_t mask = (uint16_t)(~symbol) >> 0x8;
                return (byte & mask) == (symbol & mask);
            });
    }

    constexpr auto view() const {
        return std::span(pattern.begin(), pattern.end());
    }
};

struct ScanFunction {
    // First argument is 0 if scan shall be discarded
    void (*callback)(uintptr_t, void*);
    void* payload;

    void operator ()(uintptr_t addr) const {
        (*callback)(addr, payload);
    }

    void discard() const {
        (*callback)(0, payload);
    }
};

template <std::invocable<uintptr_t> F>
    requires std::is_void_v<std::invoke_result_t<F, uintptr_t>>
inline auto make_scan_function(F&& func) {
    using C = std::decay_t<F>;

    ScanFunction res{};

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

template <void (&function)(uintptr_t)>
struct LightScanFunction {
    operator ScanFunction() const noexcept {
        auto callback = +[](uintptr_t addr, void* payload) {
            if (addr) {
                function(addr);
            }
        };

        return ScanFunction { callback, nullptr };
    }
};

}
