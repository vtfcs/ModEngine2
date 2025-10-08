#pragma once

#include <filesystem>


namespace modengine::util {

std::filesystem::path system_directory();
uintptr_t rva2addr(ptrdiff_t offset);
void patch_memory(void* mem_location, void (*patch_function)(void*, void*), void* function_payload, int32_t patch_size, bool flush_icache_post);
uintptr_t get_instruction_relative_address(uintptr_t instruction_address, unsigned int opcode_length);

}