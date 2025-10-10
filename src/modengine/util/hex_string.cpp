#include <cstring>
#include <stdexcept>

#include <spdlog/spdlog.h>

#include "modengine/util/hex_string.h"


namespace modengine::util {

using namespace spdlog;

static constexpr char hex2bin(char c) {
    if ('0' <= c && c <= '9') return (c - '0' + 0x0);
    if ('A' <= c && c <= 'F') return (c - 'A' + 0xA);
    if ('a' <= c && c <= 'f') return (c - 'a' + 0xa);
    return -1;
}

inline static constexpr bool is_space(char c) {
    return c == ' ' || '\t' <= c && c <= '\r';
}

inline static constexpr bool is_seperator(char c) {
    return is_space(c) || c == ',';
}

static constexpr std::vector<std::string_view> split_by_whitespace(const std::string_view& str) {
    std::vector<std::string_view> res;

    bool in_token = false;
    auto token_start = str.begin();

    {
        auto iter = str.begin();
        const auto send = str.end();
        for (; iter != send; ++iter) {
            auto c = *iter;

            if (in_token && is_seperator(c)) {
                res.emplace_back(token_start, iter);
                in_token = false;
            }
            else if (!in_token && !is_seperator(c)) {
                token_start = iter;
                in_token = true;
            }
            else if (c == '\0')
                break;
        }

        if (in_token) {
            res.emplace_back(token_start, iter);
        }
    }

    return res;
}

inline static constexpr bool is_wildcard(char c) {
    return c == '?' || c == '.' || c == '*';
}

static constexpr auto hex_cvt(const std::string_view& input) {
    std::vector<uint16_t> output;

    auto tokens = split_by_whitespace(input);

    output.reserve(tokens.size());

    constexpr int HEX_TOKEN_MAX_LENGTH = 16;

    for (const auto& token : tokens) {
        uint64_t mask = 0, value = 0;

        const auto token_length = token.length();

        if (token_length > HEX_TOKEN_MAX_LENGTH) {
            throw std::runtime_error(std::format("AoB pattern string contains hex token which cannot be represented as integral type - too many characters in '{}'", token));
        }

        if (token_length == 1 && is_wildcard(token[0]))
            mask = (mask << 4u) | 0xFu;

        for (auto c : token) {
            if (is_wildcard(c)) {
                mask = (mask << 4u) | 0xFu;
                value = value << 4u;
            } else {
                unsigned char cvt = hex2bin(c);
                value = (value << 4u) | cvt;
                mask = mask << 4u;
            }
        }

        const auto num_symbols = (token_length + (token_length & 1)) / 2;

        for (size_t i = 0; i < num_symbols; ++i) {
            uint16_t vl = value & 0xFF;
            uint16_t ms = mask & 0xFF;
            output.push_back((ms << 0x8) | vl);
            value = value >> 0x8u;
            mask = mask >> 0x8u;
        }
    }

    return output;
}

std::string hex_string(const std::string_view& input) {
    auto pattern = hex_cvt(input);
    std::string output;
    output.reserve(pattern.size());
    std::transform(pattern.begin(), pattern.end(), std::back_inserter(output), [](const uint16_t& s) { return (char)s; });
    return output;
}

ScanPattern hex_aob(const std::string_view& input) {
    return ScanPattern { hex_cvt(input) };
}

}