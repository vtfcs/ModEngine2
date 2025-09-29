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
    std::vector<Hook<GenericFunction>*> hooks;
    std::vector<std::unique_ptr<Hook<GenericFunction>>> owned_hook_container;

public:
    void install(Hook<GenericFunction>* hook);
    void install_acquire(Hook<GenericFunction>* hook);

    int hook_all();
    bool unhook_all();
};

}
