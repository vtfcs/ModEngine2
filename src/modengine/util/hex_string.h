#pragma once

#include <cstddef>
#include <string>

#include "modengine/util/scan_pattern.h"


namespace modengine::util {

std::string hex_string(const std::string_view& input);
ScanPattern hex_aob(const std::string_view& input);

namespace scan_pattern_literals {

inline auto operator ""_pattern(const char* input, size_t size) {
    return util::hex_aob(std::string_view(input, size));
}

inline auto operator ""_pattern_s(const char* input, size_t size) {
    return util::hex_string(std::string_view(input, size));
}

}

}
