#pragma once

#include <string>
#include <vector>


namespace modengine {

struct ScanPattern {
    std::string pattern;
    std::vector<short> wildcards;
    std::string signature;
};

}