
#include "modengine/util/hex_string.h"

#include <spdlog/spdlog.h>


namespace modengine::util {

using namespace spdlog;

static constexpr char hex2bin(char c) {
    if ('0' <= c && c <= '9') return (c - '0' + 0x0);
    if ('A' <= c && c <= 'F') return (c - 'A' + 0xA);
    if ('a' <= c && c <= 'f') return (c - 'a' + 0xa);
    return -1;
}

template <bool use_wildcards>
static auto hex_cvt(const char* input) {

    std::stringstream input_stream { input };
    std::conditional_t<use_wildcards, std::vector<uint16_t>, std::stringstream> output;

    while (!input_stream.eof()) {
        char lo;
        char hi;

        input_stream >> hi;

        if (input_stream.eof()) {
            lo = hi;
            hi = 0;
        }
        else {
            input_stream >> lo;
        }

        auto cvt = 16 * hex2bin(hi) + hex2bin(lo);

        if constexpr (use_wildcards) {
            output.push_back((hi == '?' && lo == '?') ? 0x100 : cvt);
        }
        else {
            output << cvt;
        }
    }

    if constexpr (use_wildcards) {
        return ScanPattern { std::move(output) };
    }
	else {
        return output.str();
    }
}

std::string hex_string(const char* input) {
    return hex_cvt<false>(input);
}

ScanPattern hex_aob(const char* input) {
    return hex_cvt<true>(input);
}

}