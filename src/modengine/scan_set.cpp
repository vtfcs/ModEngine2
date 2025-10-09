
#include <spdlog/spdlog.h>

#include "scan_set.h"
#include "modengine/util/format_scan_pattern.h"


namespace modengine {

using namespace spdlog;

void ScanSet::process_all(const MemoryScanner& scanner) {
	for (const auto& [pattern, function] : m_scans) {

        debug("Scanning for memory pattern {}", pattern);
        auto loc = scanner.find(pattern);
        if (!loc) {
            error("Could not find memory pattern {}", pattern);
            function.discard();
            continue;
        }
        auto addr = loc->first;
        debug("Found address at 0x{:08x}", addr);

        function(addr);
    }

    // Every Scan is now applied or discarded, so they should all be removed
    m_scans.clear();
}

void ScanSet::schedule(ScanPattern pattern, ScanFunction function) {
    m_scans.emplace_back(std::move(pattern), std::move(function));
}

}
