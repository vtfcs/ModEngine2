#pragma once

#include <utility>
#include <vector>
#include "modengine/util/memory_scanner.h"


namespace modengine {

class ScanSet {
private:
    std::vector<std::pair<ScanPattern, ScanFunction>> m_scans;

public:
    void process_all(const MemoryScanner& scanner);
    void schedule(ScanPattern pattern, ScanFunction function);
};

}
