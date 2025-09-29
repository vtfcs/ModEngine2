
#include <windows.h>
#include "patch_set.h"
#include "util/platform.h"


namespace modengine {


int PatchSet::apply_all() {
	int count = 0;
    for (const auto& [patch, function] : m_patches) {
        util::patch_memory((void*)patch.m_location, (void(*)(void*, void*))function.callback, function.payload, patch.m_size, patch.m_type == PATCH_MEM_CODE);
        count++;
    }

    // Every patch is now applied or discarded, so they should all be removed
    m_patches.clear();

    return count;
}

void PatchSet::install(Patch patch, PatchFunction function) {
    m_patches.emplace_back(std::move(patch), std::move(function));
}

}
