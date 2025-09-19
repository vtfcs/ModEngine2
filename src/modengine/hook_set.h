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
struct NoHookData { };

namespace util {
    template <typename T, typename ... Us>
    concept any_of = (std::same_as<T, Us> || ...);
}

template <typename T>
concept HookDataObject = util::any_of<T, NoHookData, ScannedHookData, legacy::Hook<GenericFunctionPointer>*, legacy::ScannedHook<GenericFunctionPointer>*>;

class HookDataBinder {
    using Hk = Hook<GenericFunctionPointer>;
    using Key = Hk*;
    using Data = std::variant<NoHookData, ScannedHookData, legacy::Hook<GenericFunctionPointer>*, legacy::ScannedHook<GenericFunctionPointer>*>;
private:
    std::unordered_map<Key, Data> hook_data;

    bool valid_hook_binding(Key hook, const Data& data);

public:
    void bind(Key hook, HookDataObject auto data) {
        if (!hook_data.contains(hook)) {
            Data dt = std::move(data);
            if (valid_hook_binding(hook, dt))
                hook_data.insert(std::make_pair(hook, std::move(dt)));
        }
    }
    void process_all(std::vector<Hk*>& hooks);
    void update_all();
};


class HookSet {
private:
    HookDataBinder hook_binder;
    std::vector<Hook<GenericFunctionPointer>*> installed_hooks;
    std::vector<std::unique_ptr<Hook<GenericFunctionPointer>>> owned_hook_container;

public:
    void install(Hook<GenericFunctionPointer>* hook, HookDataObject auto data) {
        assert(hook->applied == false);
        hook_binder.bind(hook, std::move(data));
    }
    void install(Hook<GenericFunctionPointer>* hook) {
        install(hook, NoHookData {});
    }
    void install_acquire(Hook<GenericFunctionPointer>* hook, HookDataObject auto data) {
        owned_hook_container.push_back(std::unique_ptr<Hook<GenericFunctionPointer>>(hook));
        install(hook, std::move(data));
    }

    bool hook_all();
    bool unhook_all();
};

}
