#pragma once

#include <vector>
#include <span>
#include <algorithm>
#include <execution>


namespace modengine {

struct ScanPattern {
    std::vector<uint16_t> pattern;

    ScanPattern() = default;
    ScanPattern(const uint16_t* symbols, int32_t num_symbols)
        : pattern(symbols, symbols + num_symbols)
    { }
    ScanPattern(std::vector<uint16_t> pt)
        : pattern(std::move(pt))
    { }

    auto search_sequential(const std::span<const uint8_t>& region_view) const {
        const auto pattern_size = pattern.size();
        const auto max_search_start = (ptrdiff_t)(region_view.size() - pattern_size);
        for (int i = 0; i < max_search_start; i++) {
            bool found = true;
            for (int j = 0; j < pattern_size; j++) {
                if (auto symbol = pattern[j]; region_view[i + j] != symbol && symbol <= 0xFF) {
                    found = false;
                    break;
                }
            }
            if (found) {
                return region_view.begin() + i;
            }
        }

        return region_view.end();
    }

    auto search(const std::span<const uint8_t>& region_view) const {
        return std::search(std::execution::par, region_view.begin(), region_view.end(), pattern.begin(), pattern.end(),
            [](const uint8_t& byte, const uint16_t& symbol) {
                return byte == symbol || symbol > 0xFF;
            });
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

namespace std {
    template <typename CharT>
    struct formatter<modengine::ScanPattern, CharT> {
        enum Wildcard {
            QUESTION_MARK,
            STAR
        };

        Wildcard wildcard = QUESTION_MARK;
        bool uppercase = false;
        bool comma = false;

        constexpr auto parse(auto& ctx) {
            auto it = ctx.begin();
            auto end = ctx.end();

            if (it != end && *it == '*') {
                wildcard = STAR;
                ++it;
            }
            if (it != end && *it == '#') {
                comma = true;
                ++it;
            }
            if (it != end && *it == 'x') {
                ++it;
            }
            else if (it != end && *it == 'X') {
                uppercase = true;
                ++it;
            }

            if (it != end && *it != '}')
                throw format_error("Invalid format args for ScanPattern");

            return it;
        }

        auto format(const modengine::ScanPattern& s, auto& ctx) const {
            auto out = ctx.out();
            *out++ = (CharT)'[';
            
            auto sbegin = s.pattern.begin();
            auto send = s.pattern.end();

            if (sbegin != send) {
                auto sym = *sbegin;
                if (sym > 0xFF) {
                    if (wildcard == STAR) {
                        std::format_to(out, "**");
                    }
                    else {
                        std::format_to(out, "??");
                    }
                }
                else {
                    if (uppercase) {
                        std::format_to(out, "{:02X}", sym);
                    }
                    else {
                        std::format_to(out, "{:02x}", sym);
                    }
                }
                ++sbegin;
            }

            while (sbegin != send) {
                auto sym = *sbegin;
                if (sym > 0xFF) {
                    if (comma) {
                        if (wildcard == STAR) {
                            std::format_to(out, ", **");
                        }
                        else {
                            std::format_to(out, ", ??");
                        }
                    }
                    else {
                        if (wildcard == STAR) {
                            std::format_to(out, " **");
                        }
                        else {
                            std::format_to(out, " ??");
                        }
                    }
                }
                else {
                    if (comma && uppercase) {
                        std::format_to(out, ", {:02X}", sym);
                    }
                    else if (comma && !uppercase) {
                        std::format_to(out, ", {:02x}", sym);
                    }
                    else if (!comma && uppercase) {
                        std::format_to(out, " {:02X}", sym);
                    } 
                    else {
                        std::format_to(out, " {:02x}", sym);
                    }
                }

                ++sbegin;
            }

            *out++ = (CharT)']';

            return out;
        }
    };
}

namespace fmt {
template <typename CharT>
struct formatter<modengine::ScanPattern, CharT> : std::formatter<modengine::ScanPattern, CharT> { };
}
