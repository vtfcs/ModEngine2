#include "modengine/util/hex_string.h"

#include <spdlog/spdlog.h>


namespace modengine::util {

using namespace spdlog;

static constexpr char hex2bin(char c) {
    if ('0' <= c && c <= '9') return (c - '0');
    if ('A' <= c && c <= 'F') return (c - 'A' + 10);
    if ('a' <= c && c <= 'f') return (c - 'a' + 10);
    return -1;
}

template <bool use_wildcards>
static auto hex_cvt(const char* input) {

    std::stringstream input_stream { input };
    std::stringstream output;
    std::vector<short> wildcards;

    short index = 0;
    while (!input_stream.eof()) {
        char lo;
        char hi;

        input_stream >> hi;
        input_stream >> lo;

        if (input_stream.eof()) {
            break;
        }

        if (use_wildcards && lo == '?' && hi == '?') {
            output << (char)0;
            wildcards.push_back(index);
        }
        else {
            output << (char) (16 * hex2bin(hi) + hex2bin(lo));
        }
        index++;
    }

    if constexpr (use_wildcards) {
        return ScanPattern { output.str(), std::move(wildcards), std::string{ input } };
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