#include "modengine/util/hex_string.h"

#include <spdlog/spdlog.h>


namespace modengine::util {

using namespace spdlog;

char hex2bin(char c)
{
    if ('0' <= c && c <= '9') return (c - '0');
    if ('A' <= c && c <= 'F') return (c - 'A' + 10);
    if ('a' <= c && c <= 'f') return (c - 'a' + 10);
    return -1;
}

template <bool use_wildcards>
static auto hex_cvt(const char* input) {
    ScanPattern result;
    std::stringstream input_stream { input };
    std::stringstream output;

    short index = 0;
    while (!input_stream.eof()) {
        char lo;
        char hi;

        input_stream >> lo;
        input_stream >> hi;

        if (input_stream.eof()) {
            break;
        }

        if (use_wildcards && lo == '?' && hi == '?') {
            output << (char)0;
            result.wildcards.push_back(index);
        }
        else {
            output << (char) (16 * hex2bin(lo) + hex2bin(hi));
        }
        index++;
    }

    if constexpr (use_wildcards) {
        result.signature = input;
        result.pattern = output.str();
        return result;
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