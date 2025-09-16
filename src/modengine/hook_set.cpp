
#include <spdlog/spdlog.h>

#include "hook_set.h"

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

using namespace spdlog;

void HookSet::install(Hook<GenericFunctionPointer>* hook)
{
    assert(hook->applied == false);
    hooks.push_back(std::unique_ptr<Hook<GenericFunctionPointer>>(hook));
}

void HookSet::install(ScannedHook<GenericFunctionPointer>* hook)
{
    assert(hook->applied == false);
    scanned_hooks.push_back(std::unique_ptr<ScannedHook<GenericFunctionPointer>>(hook));
}

bool HookSet::hook_all()
{
    std::vector<std::pair<uintptr_t, int>> scanned_hook_addresses;
    scanned_hook_addresses.reserve(scanned_hooks.size());

    // Separate memory scans from Detour actions, such that
    // no manual modification to any page protection is done between DetourTransactionBegin and DetourTransactionCommit
    for (int scanned_hook_index = 0; const auto& hook : scanned_hooks) {
        int idx = scanned_hook_index++;

        if (hook->applied) {
            continue;
        }

        debug("Searching for instruction pattern {}", hook->pattern.signature);

        auto loc = memory_scanner_global->find(hook->pattern);
        if (!loc) {
            error("Could not find pattern {}", hook->pattern.signature);
            continue;
        }
        auto addr = loc->first;

        static constexpr int NEAR_CALL_LENGTH = 5;
        static constexpr int NEAR_JUMP_LENGTH = NEAR_CALL_LENGTH;
        static constexpr int NEAR_JUMP_OPCODE_START = 0xe9;

        addr += hook->offset;
        debug("Found address at 0x{0:08x}", addr);
        if (hook->mode == SCAN_CALL_INST) {
            // Assume near call x64 instruction for now
            int32_t offset = 0;
            std::memcpy(&offset, (void*)(addr + 1), sizeof(offset));
            uintptr_t address = addr + NEAR_CALL_LENGTH + (int64_t)offset;
            debug("Jump offset is 0x{0:04x}. Final offset is 0x{1:08x}", offset, address);

            // If the called function starts with a JMP, it's a thunk function that needs to be followed
            if (*(uint8_t*)address == NEAR_JUMP_OPCODE_START) {
                std::memcpy(&offset, (void*)(address + 1), sizeof(offset));
                address += NEAR_JUMP_LENGTH + (int64_t)offset;
                debug("Jump offset is 0x{0:04x}. Final offset is 0x{1:08x}", offset, address);
            }
            scanned_hook_addresses.emplace_back(address, idx);
        }
        else {
            scanned_hook_addresses.emplace_back(addr, idx);
        }

        hook->applied = true;
    }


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

    for (const auto& [address, idx] : scanned_hook_addresses) {
        debug("Applying hook at address 0x{:08x}", address);

        const auto& hook = scanned_hooks[idx];

        hook->original = reinterpret_cast<GenericFunctionPointer>(address);

        txn_status = DetourAttach((PVOID*)&hook->original, (PVOID)hook->replacement);

        if (txn_status != NO_ERROR) {
            (void)DetourTransactionAbort();
            break;
        }

        count++;
    }

    info("Applied {} hooks", count);
    txn_status = DetourTransactionCommit();
    return txn_status == NO_ERROR;
}

bool HookSet::unhook_all()
{
    DetourTransactionBegin();

    for (const auto& hook : hooks) {
        if (hook->applied)
            DetourDetach((PVOID*)&hook->original, (PVOID)hook->replacement);
    }

    for (const auto& hook : scanned_hooks) {
        if (hook->applied)
            DetourDetach((PVOID*)&hook->original, (PVOID)hook->replacement);
    }

    DetourTransactionCommit();
    return true;
}

}