#include <format>

#include "scan_pattern.h"


namespace modengine::detail {

template <typename A>
concept array_or_ref = std::is_bounded_array_v<std::remove_reference_t<A>>;

template <array_or_ref First, array_or_ref ... Rest>
constexpr auto concat(First&& first, Rest&& ... rest) {
    auto ls = std::to_array(std::forward<First>(first));
    if constexpr (sizeof...(Rest) > 0) {
        auto rs = concat(std::forward<Rest>(rest)...);
        using CharT = typename decltype(ls)::value_type;
        constexpr auto res_size = std::tuple_size_v<decltype(ls)> + std::tuple_size_v<decltype(rs)> - 1;
        std::array<CharT, res_size> res;
        auto out = std::copy(ls.begin(), ls.end() - 1, res.begin());
        std::copy(rs.begin(), rs.end(), out);
        return res;
    }
    else {
        return ls;
    }
}

template <typename CharU, array_or_ref ... Arrays>
constexpr auto concat_as(Arrays&&... arrays) {
    static_assert(sizeof...(Arrays) > 0, "Cannot concatenate empty list of strings");
    auto base = concat(std::forward<Arrays>(arrays)...);
    using CharT = typename decltype(base)::value_type;
    constexpr auto res_size = std::tuple_size_v<decltype(base)>;
    std::array<CharU, res_size> res;
    std::transform(base.begin(), base.end(), res.begin(), [](const CharT& ch) { return (CharU)ch; });
    return res;
}

constexpr auto array_str_view(auto& array) {
    return std::basic_string_view { std::begin(array), std::end(array) - 1 };
}

template <auto array>
constexpr auto array_str_view_const() {
    return array_str_view(array);
}

template <typename CharT, template <typename> class ParseContext, template <typename, typename> class FormatContext, template <typename> class FormatFunctions, class FormatError>
struct ScanPatternFormatter {
    enum Wildcard {
        QUESTION_MARK,
        DOT,
        STAR
    };

    using ff = FormatFunctions<CharT>;

    Wildcard wildcard = QUESTION_MARK;
    bool uppercase = false;
    bool comma = false;
    unsigned int field_width = 2;
    unsigned int apostrophe_dist = 0;

    static constexpr int HEX_TOKEN_MAX_LENGTH = 16;
    static constexpr int HEX_TOKEN_MIN_LENGTH = 2;

    constexpr auto parse(ParseContext<CharT>& ctx) {
        auto it = ctx.begin();
        const auto end = ctx.end();

        if (it != end && *it == '.') {
            wildcard = DOT;
            ++it;
        } else if (it != end && *it == '*') {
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
                throw FormatError("ScanPattern format args: element field width must be less than or equal to 16");
            if (new_width < HEX_TOKEN_MIN_LENGTH)
                throw FormatError("ScanPattern format args: element field width must be greater than or equal to 2");
            if (new_width & 1)
                throw FormatError("ScanPattern format args: element field width must be an even number");
            field_width = new_width;
        }

        if (it != end && *it == '\'') {
            ++it;
            if (it != end && *it == '0') {
                apostrophe_dist = 0;
                ++it;
            } else if (it != end && '1' <= *it && *it <= '9') {
                unsigned int apo_dist = *it - '0';
                ++it;
                if (it != end && '0' <= *it && *it <= '5') {
                    apo_dist = 10 * apo_dist + (*it - '0');
                    ++it;
                }
                if (apo_dist >= field_width)
                    throw FormatError("ScanPattern format args: digit separator distance must be less than element field width (16)");
                if (apo_dist <= HEX_TOKEN_MIN_LENGTH)
                    throw FormatError("ScanPattern format args: digit separator distance must be greater than 2");
                if (apo_dist & 1)
                    throw FormatError("ScanPattern format args: digit separator distance must be an even number");
                apostrophe_dist = apo_dist;
            }
        }

        if (it != end && *it == 'x') {
            ++it;
        } else if (it != end && *it == 'X') {
            uppercase = true;
            ++it;
        }

        if (it != end && *it != '}')
            throw FormatError("Invalid format args for ScanPattern");

        return it;
    }


    template <Wildcard wc, bool uc>
    auto format_symbol_eval(auto out, uint16_t sym) const {
        bool hi_wildcard = sym & 0xF000;
        bool lo_wildcard = sym & 0x0F00;

        auto lo = sym & 0x0F;
        auto hi = (sym >> 4u) & 0x0F;
        auto hilo = sym & 0xFF;

        constexpr auto&& wc_display = wc == DOT ? "." : (wc == STAR ? "*" : "?");
        constexpr auto&& hex_fmt = uc ? "X" : "x";

        constexpr auto none_fmt = array_str_view_const<concat_as<CharT>(wc_display, wc_display)>();
        constexpr auto hi_fmt = array_str_view_const<concat_as<CharT>("{:1", hex_fmt, "}", wc_display)>();
        constexpr auto lo_fmt = array_str_view_const<concat_as<CharT>(wc_display, "{:1", hex_fmt, "}")>();
        constexpr auto both_fmt = array_str_view_const<concat_as<CharT>("{:02", hex_fmt, "}")>();

        if (hi_wildcard && lo_wildcard)
            return ff::format_to(out, none_fmt);
        else if (hi_wildcard)
            return ff::format_to(out, lo_fmt, lo);
        else if (lo_wildcard)
            return ff::format_to(out, hi_fmt, hi);
        else
            return ff::format_to(out, both_fmt, hilo);
    }

    using ComparableInputIterator = decltype(ScanPattern{}.view().begin());

    template <Wildcard wc, bool uc, bool cm>
    void format_symbol_seq_eval(auto out, const ComparableInputIterator seq_begin, int seq_size, bool& is_first) const {
        constexpr auto&& sep = []() -> auto&& { if constexpr (cm) return ", "; else return " "; }();

        constexpr auto sep_fmt = array_str_view_const<concat_as<CharT>(sep)>();

        if (!is_first)
            ff::format_to(out, sep_fmt);
        else
            is_first = false;

        const int apo_count = apostrophe_dist / 2;
        const bool display_apostrophe = apo_count > 0;

        int i = seq_size;
        format_symbol_eval<wc, uc>(out, seq_begin[--i]);
        while (i > 0) {
            if (display_apostrophe && (i % apo_count == 0)) {
                *out = (CharT)'\'';
            }
            format_symbol_eval<wc, uc>(out, seq_begin[--i]);
        }
    }

    template <Wildcard wc, bool uc, bool cm>
    void format_inner_eval(auto out, const ComparableInputIterator begin, const ComparableInputIterator end) const {
        const auto num_symbols = field_width / 2;

        bool is_first = true;

        auto seq = begin;

        for (; seq <= end - num_symbols; seq += num_symbols) {
            format_symbol_seq_eval<wc, uc, cm>(out, seq, num_symbols, is_first);
        }

        if (seq < end) {
            format_symbol_seq_eval<wc, uc, cm>(out, seq, (int)(end - seq), is_first);
        }
    }

    inline void format_inner(auto out, const ComparableInputIterator begin, const ComparableInputIterator end) const {
        if (wildcard == QUESTION_MARK && uppercase && comma) {
            format_inner_eval<QUESTION_MARK, true, true>(out, begin, end);
        } else if (wildcard == QUESTION_MARK && uppercase && !comma) {
            format_inner_eval<QUESTION_MARK, true, false>(out, begin, end);
        } else if (wildcard == QUESTION_MARK && !uppercase && comma) {
            format_inner_eval<QUESTION_MARK, false, true>(out, begin, end);
        } else if (wildcard == QUESTION_MARK && !uppercase && !comma) {
            format_inner_eval<QUESTION_MARK, false, false>(out, begin, end);
        } else if (wildcard == DOT && uppercase && comma) {
            format_inner_eval<DOT, true, true>(out, begin, end);
        } else if (wildcard == DOT && uppercase && !comma) {
            format_inner_eval<DOT, true, false>(out, begin, end);
        } else if (wildcard == DOT && !uppercase && comma) {
            format_inner_eval<DOT, false, true>(out, begin, end);
        } else if (wildcard == DOT && !uppercase && !comma) {
            format_inner_eval<DOT, false, false>(out, begin, end);
        } else if (wildcard == STAR && uppercase && comma) {
            format_inner_eval<STAR, true, true>(out, begin, end);
        } else if (wildcard == STAR && uppercase && !comma) {
            format_inner_eval<STAR, true, false>(out, begin, end);
        } else if (wildcard == STAR && !uppercase && comma) {
            format_inner_eval<STAR, false, true>(out, begin, end);
        } else if (wildcard == STAR && !uppercase && !comma) {
            format_inner_eval<STAR, false, false>(out, begin, end);
        }
    }

    template <typename OutputIt>
    auto format(const ScanPattern& s, FormatContext<OutputIt, CharT>& ctx) const {
        auto out = ctx.out(); // assume back_insert_iterator
        *out = (CharT)'[';

        auto sview = s.view();
        format_inner(out, sview.begin(), sview.end());

        *out = (CharT)']';

        return out;
    }
};

template <typename CharT>
struct StdFormatFunctions {
    template <typename OutputIt, typename ... Args>
    static auto format_to(OutputIt out, std::basic_format_string<CharT, std::type_identity_t<Args>...> fmt, Args&& ... args) {
        return std::format_to(out, fmt, std::forward<Args>(args)...);
    }
};

template <typename CharT>
struct FmtFormatFunctions {
    template <typename OutputIt, typename ... Args>
    static auto format_to(OutputIt out, fmt::basic_format_string<CharT, std::type_identity_t<Args>...> fmt, Args&& ... args) {
        return fmt::format_to(out, fmt, std::forward<Args>(args)...);
    }
};

template <typename CharT>
using std_ScanPatternFormatter = ScanPatternFormatter<CharT, std::basic_format_parse_context, std::basic_format_context, StdFormatFunctions, std::format_error>;

template <typename CharT>
using fmt_ScanPatternFormatter = ScanPatternFormatter<CharT, fmt::basic_format_parse_context, fmt::basic_format_context, FmtFormatFunctions, fmt::format_error>;

}

namespace std {
template <typename CharT>
struct formatter<modengine::ScanPattern, CharT> : modengine::detail::std_ScanPatternFormatter<CharT> { };
}

namespace fmt {
template <typename CharT>
struct formatter<modengine::ScanPattern, CharT> : modengine::detail::fmt_ScanPatternFormatter<CharT> { };
}