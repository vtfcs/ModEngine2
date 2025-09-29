#pragma once

#include <utility>
#include <vector>

#include "modengine/patch.h"


namespace modengine {
class PatchSet {
private:
    std::vector<std::pair<Patch, PatchFunction>> m_patches;

public:
    int apply_all();
    void install(Patch patch, PatchFunction function);
};
}
