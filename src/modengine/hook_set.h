#pragma once

#include <stdexcept>
#include <unordered_set>
#include <vector>

#include <windows.h>
#include <detours/detours.h>
#include <memory>

#include "game_info.h"
#include "modengine/hook.h"


namespace modengine {

class HookSet {
private:
    std::vector<std::unique_ptr<Hook<GenericFunctionPointer>>> hooks;
    std::vector<std::unique_ptr<ScannedHook<GenericFunctionPointer>>> scanned_hooks;
public:
    void install(Hook<GenericFunctionPointer>* hook);
    void install(ScannedHook<GenericFunctionPointer>* hook);

    bool hook_all();
    bool unhook_all();
};

}
