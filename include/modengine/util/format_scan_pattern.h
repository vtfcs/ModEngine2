#include <format>

#include "scan_pattern.h"


namespace std {
    template <typename CharT>
    struct formatter<modengine::ScanPattern, CharT> {
        enum Wildcard {
            QUESTION_MARK,
            DOT,
            STAR
        };

        Wildcard wildcard = QUESTION_MARK;
        bool uppercase = false;
        bool comma = false;
        unsigned int field_width = 2;

        static constexpr int HEX_TOKEN_MAX_LENGTH = 16;

        constexpr auto parse(auto& ctx) {
            auto it = ctx.begin();
            const auto end = ctx.end();

            if (it != end && *it == '.') {
                wildcard = DOT;
                ++it;
            }
            else if (it != end && *it == '*') {
                wildcard = STAR;
                ++it;
            }

            if (it != end && *it == '#') {
                comma = true;
                ++it;
            }

            if (it != end && '1' <= *it && *it <= '9') {
                unsigned int new_width = *it - '0';
                ++it;
                if (it != end && '0' <= *it && *it <= '6') {
                    new_width = 10 * new_width + (*it - '0');
                    ++it;
                }
                if (new_width > HEX_TOKEN_MAX_LENGTH)
                    new_width = HEX_TOKEN_MAX_LENGTH;
                field_width = new_width + (new_width & 1);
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

        auto format_symbol(auto out, uint16_t sym) const {
            bool hi_wildcard = sym & 0xF000;
            bool lo_wildcard = sym & 0x0F00;

            auto lo = sym & 0x0F;
            auto hi = (sym >> 4u) & 0x0F;
            auto hilo = sym & 0xFF;

            if (hi_wildcard && lo_wildcard) {
                if (wildcard == DOT)
                    return std::format_to(out, "..");
                else if (wildcard == STAR)
                    return std::format_to(out, "**");
                else
                    return std::format_to(out, "??");
            } else if (hi_wildcard) {
                if (wildcard == DOT)
                    if (uppercase)
                        return std::format_to(out, ".{:1X}", lo);
                    else
                        return std::format_to(out, ".{:1x}", lo);
                else if (wildcard == STAR)
                    if (uppercase)
                        return std::format_to(out, "*{:1X}", lo);
                    else
                        return std::format_to(out, "*{:1x}", lo);
                else
                    if (uppercase)
                        return std::format_to(out, "?{:1X}", lo);
                    else
                        return std::format_to(out, "?{:1x}", lo);
            } else if (lo_wildcard) {
                if (wildcard == DOT)
                    if (uppercase)
                        return std::format_to(out, "{:1X}.", hi);
                    else
                        return std::format_to(out, "{:1x}.", hi);
                else if (wildcard == STAR)
                    if (uppercase)
                        return std::format_to(out, "{:1X}*", hi);
                    else
                        return std::format_to(out, "{:1x}*", hi);
                else
                    if (uppercase)
                        return std::format_to(out, "{:1X}?", hi);
                    else
                        return std::format_to(out, "{:1x}?", hi);
            } else {
                if (uppercase)
                    return std::format_to(out, "{:02X}", hilo);
                else
                    return std::format_to(out, "{:02x}", hilo);
            }
        }

        void format_symbol_seq(auto out, auto ptr, int seq_size, bool& is_first) const {
            if (!is_first) {
                if (comma)
                    std::format_to(out, ",");
                std::format_to(out, " ");
            }
            else
                is_first = false;

            for (int i = seq_size; i > 0; --i) {
                format_symbol(out, ptr[i - 1]);
            }
        }

        auto format(const modengine::ScanPattern& s, auto& ctx) const {
            auto out = ctx.out(); // assume back_insert_iterator
            *out = (CharT)'[';
            
            auto ptr = s.view().data();
            const auto end_ptr = ptr + s.view().size();

            const auto num_symbols = field_width / 2;

            bool is_first = true;

            for (; ptr <= end_ptr - num_symbols; ptr += num_symbols) {
                format_symbol_seq(out, ptr, num_symbols, is_first);
            }

            if (ptr < end_ptr) {
                format_symbol_seq(out, ptr, (int)(end_ptr - ptr), is_first);
            }

            *out = (CharT)']';

            return out;
        }
    };
}

namespace fmt {
template <typename CharT>
struct formatter<modengine::ScanPattern, CharT> : std::formatter<modengine::ScanPattern, CharT> { };
}