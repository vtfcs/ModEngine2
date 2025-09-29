
#include <spdlog/spdlog.h>

#include "modengine/util/memory_scanner.h"
#include "hook_set.h"

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

using namespace spdlog;


void HookSet::install(Hook<GenericFunction>* hook) {
    if (hook->original != nullptr && hook->replacement != nullptr) {
        hooks.push_back(hook);
    }
}

void HookSet::install_acquire(Hook<GenericFunction>* hook) {
    owned_hook_container.push_back(std::unique_ptr<Hook<GenericFunction>>(hook));
    install(hook);
}


int HookSet::hook_all()
{
    auto txn_status = DetourTransactionBegin();

    if (txn_status != NO_ERROR) {
        throw std::runtime_error("Unable to create a Detours transaction");
    }

    auto count = 0;

    for (const auto& hook : hooks) {
        if (hook->applied) {
            continue;
        }

        debug("Applying hook at address 0x{0:08x}", reinterpret_cast<uintptr_t>(hook->original));

        txn_status = DetourAttach((PVOID*)&hook->original, (PVOID)hook->replacement);

        if (txn_status != NO_ERROR) {
            (void)DetourTransactionAbort();
            break;
        }

        hook->applied = true;
        count++;
    }

    info("Applied {} hooks", count);
    txn_status = DetourTransactionCommit();

    if (txn_status != NO_ERROR) {
        error("Filed to commit Detour transactions");
        return -1;
    }

    return count;
}

bool HookSet::unhook_all()
{
    DetourTransactionBegin();

    for (const auto& hook : hooks) {
        if (hook->applied)
            DetourDetach((PVOID*)&hook->original, (PVOID)hook->replacement);
    }

    DetourTransactionCommit();

    return true;
}

}