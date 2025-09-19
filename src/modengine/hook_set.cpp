
#include <spdlog/spdlog.h>

#include "hook_set.h"

namespace modengine {

extern std::shared_ptr<MemoryScanner> memory_scanner_global;

using namespace spdlog;


static uintptr_t get_address_from_scan(const ScannedHookData& scan_data) {
    debug("Searching for instruction pattern {}", scan_data.pattern.signature);

    auto loc = memory_scanner_global->find(scan_data.pattern);
    if (!loc) {
        error("Could not find pattern {}", scan_data.pattern.signature);
        return 0; // Function can never be at address 0
    }
    auto addr = loc->first;

    static constexpr int NEAR_CALL_LENGTH = 5;
    static constexpr int NEAR_JUMP_LENGTH = NEAR_CALL_LENGTH;
    static constexpr int NEAR_JUMP_OPCODE_START = 0xe9;

    addr += scan_data.offset;
    debug("Found address at 0x{0:08x}", addr);
    if (scan_data.mode == SCAN_CALL_INST) {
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
        return address;
    }
    
    return addr;
}


struct HookDataValidBindVisitor {
    Hook<GenericFunctionPointer>* hook;

    bool operator ()(const NoHookData& data) {
        return hook->original != nullptr && hook->replacement != nullptr;
    }

    bool operator ()(const ScannedHookData& data) {
        return hook->replacement != nullptr && !data.pattern.pattern.empty();
    }

    bool operator ()(legacy::Hook<GenericFunctionPointer>* data) {
        return data->original != nullptr && data->replacement != nullptr;
    }

    bool operator ()(legacy::ScannedHook<GenericFunctionPointer>* data) {
        return data->replacement != nullptr && !data->pattern.pattern.empty();
    }
};


bool HookDataBinder::valid_hook_binding(Key hook, const Data& data) {
    return std::visit(HookDataValidBindVisitor { hook }, data);
}


struct HookDataProcessVisitor {
    Hook<GenericFunctionPointer>* hook;

    bool operator ()(const NoHookData& data) {
        return true;
    }

    bool operator ()(const ScannedHookData& data) {
        if (auto address = get_address_from_scan(data); address) {
            hook->original = (GenericFunctionPointer)address;
            return true;
        }
        return false;
    }

    bool operator ()(legacy::Hook<GenericFunctionPointer>* data) {
        hook->original = data->original;
        hook->replacement = data->replacement;
        return true;
    }

    bool operator ()(legacy::ScannedHook<GenericFunctionPointer>* data) {
        auto pattern = ScanPattern { data->pattern.pattern, data->pattern.wildcards, "<UNKNOWN>" };
        auto scan_data = ScannedHookData { std::move(pattern), data->offset, data->mode };
        if (auto address = get_address_from_scan(scan_data); address) {
            hook->original = (GenericFunctionPointer)address;
            hook->replacement = data->replacement;
            return true;
        }
        return false;
    }
};


void HookDataBinder::process_all(std::vector<Hook<GenericFunctionPointer>*>& hooks) {
    for (const auto& binding : hook_data) {
        if (binding.first->applied)
            continue;

        if (std::visit(HookDataProcessVisitor{ binding.first }, binding.second)) {
            hooks.push_back(binding.first);
        }
    }
}

struct HookDataUpdateVisitor {
    Hook<GenericFunctionPointer>* hook;

    void operator ()(const NoHookData& data) { }

    void operator ()(const ScannedHookData& data) { }

    void operator ()(legacy::Hook<GenericFunctionPointer>* data) {
        if (hook->applied) {
            data->original = hook->original;
            data->applied = true;
        }
    }

    void operator ()(legacy::ScannedHook<GenericFunctionPointer>* data) {
        if (hook->applied) {
            data->original = hook->original;
            data->applied = true;
        }
    }
};

void HookDataBinder::update_all() {
    for (const auto& binding : hook_data) {
        std::visit(HookDataUpdateVisitor { binding.first }, binding.second);
    }
}


bool HookSet::hook_all()
{
    hook_binder.process_all(installed_hooks);

    auto txn_status = DetourTransactionBegin();

    if (txn_status != NO_ERROR) {
        throw std::runtime_error("Unable to create a Detours transaction");
    }

    auto count = 0;

    for (const auto& hook : installed_hooks) {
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

    hook_binder.update_all();

    return txn_status == NO_ERROR;
}

bool HookSet::unhook_all()
{
    DetourTransactionBegin();

    for (const auto& hook : installed_hooks) {
        if (hook->applied)
            DetourDetach((PVOID*)&hook->original, (PVOID)hook->replacement);
    }

    DetourTransactionCommit();

    hook_binder.update_all();

    return true;
}

}