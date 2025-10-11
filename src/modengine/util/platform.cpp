#include <windows.h>

#include <spdlog/spdlog.h>

#include "platform.h"


extern HANDLE g_hProcess;

namespace modengine::util {

std::filesystem::path system_directory() {
    TCHAR system_folder[MAX_PATH + 1];
    if (!GetSystemDirectory(system_folder, MAX_PATH + 1)) {
        throw std::runtime_error("GetSystemDirectory(..., MAX_PATH) failed");
    }

    return { system_folder };
}

uintptr_t rva2addr(ptrdiff_t offset) {
    return (uintptr_t)GetModuleHandle(nullptr) + offset;
}

void patch_memory(void* mem_location, void (*patch_function)(void*, void*), void* function_payload, int32_t patch_size, bool flush_icache_atfer) {
    if (patch_size <= 0) {
        spdlog::warn("Tried to apply patch at address {:p} with size {:#02x}", mem_location, patch_size);
        return;
    }

    spdlog::debug("Applying patch at address {:p} with size {:#02x}", mem_location, patch_size);
    DWORD oldProtect;
    if (!VirtualProtect(mem_location, patch_size, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        throw std::runtime_error("Unable to change process memory protection flags");
    }
    (*patch_function)(mem_location, function_payload);
    VirtualProtect(mem_location, patch_size, oldProtect, &oldProtect);

    if (flush_icache_atfer) {
        FlushInstructionCache(g_hProcess, (const void*)mem_location, patch_size);
    }
}

uintptr_t get_instruction_relative_address(uintptr_t instruction_address, unsigned int opcode_length) {
    // assume layout of opcode followed by 4 byte signed int offset
    const auto instruction_length = opcode_length + 4;
    int32_t offset = 0;
    // use memcpy as portable version of unaligned int read
    std::memcpy(&offset, reinterpret_cast<void*>(instruction_address + opcode_length), sizeof(offset));
    return instruction_address + instruction_length + (int64_t)offset;
}

}
