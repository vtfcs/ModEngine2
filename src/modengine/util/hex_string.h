#pragma once

#include <cstddef>
#include <algorithm>
#include <string>
#include <stdexcept>
#include <sstream>

#include "modengine/util/memory_scanner.h"

namespace modengine {

namespace util {

std::string hex_string(const char* input);
ScanPattern hex_aob(const char* input);

}

inline auto operator ""_aob(const char* input, size_t size) {
    return util::hex_aob(input);
}

inline auto operator ""_aob_s(const char* input, size_t size) {
    return util::hex_string(input);
}

}