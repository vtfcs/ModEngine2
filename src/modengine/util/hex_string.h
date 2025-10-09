#pragma once

#include <cstddef>
#include <string>

#include "modengine/util/scan_pattern.h"


namespace modengine {

namespace util {

std::string hex_string(const std::string_view& input);
ScanPattern hex_aob(const std::string_view& input);

}

inline auto operator ""_aob(const char* input, size_t size) {
    return util::hex_aob(std::string_view(input, size));
}

inline auto operator ""_aob_s(const char* input, size_t size) {
    return util::hex_string(std::string_view(input, size));
}

}