#pragma once

#include <string>
#include <vector>


namespace modengine {

struct ScanPattern {
    std::string pattern;
    std::vector<short> wildcards;
    std::string signature;

    auto search(const std::string_view& region_view) const {
        const auto max_search_start = (ptrdiff_t)(region_view.length() - pattern.length());
        size_t wildcard_length = wildcards.size();
        for (int i = 0; i < max_search_start; i++) {
            bool found = true;
            int wildcard_index = 0;
            for (int j = 0; j < pattern.length(); j++) {
                if (region_view[i + j] != pattern[j]) {
                    if (wildcard_index < wildcard_length && wildcards[wildcard_index] == j) {
                        wildcard_index++;
                        continue;
                    }
                    found = false;
                    break;
                }
            }
            if (found) {
                return region_view.begin() + i;
            }
        }

        return region_view.end();
    }
};

// Extension Connector Version 1 API
namespace legacy {
struct ScanPattern {
    std::string pattern;
    std::vector<short> wildcards;
};
}

}