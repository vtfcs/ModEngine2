#include <kiero.h>
#include "base_extension.h"

#include "modengine/util/hex_string.h"
#include "modengine/util/platform.h"
#include "modengine/lifecycle/render.h"
#include <spdlog/spdlog.h>

using namespace spdlog;
namespace modengine::ext {

static auto hooked_DirectInput8Create = new Hook<fnDirectInput8Create>();
static long(__stdcall* original_D3D11Present)(IDXGISwapChain*, UINT, UINT) = nullptr;

/** This hook is exported as a symbol, so we need to make sure it's not mangled */
extern "C" __declspec(dllexport) HRESULT __cdecl DirectInput8Create(
    HINSTANCE hinst,
    DWORD dwVersion,
    REFIID riidltf,
    LPVOID* ppvOut,
    LPUNKNOWN punkOuter)
{
    return hooked_DirectInput8Create->original(hinst, dwVersion, riidltf, ppvOut, punkOuter);
}

long __stdcall hooked_D3D11Present(IDXGISwapChain* swap_chain, UINT sync_interval, UINT flags)
{
    lifecycle::on_frame.fire(swap_chain, sync_interval, flags);

    return original_D3D11Present(swap_chain, sync_interval, flags);
}

void increase_fmod_allocation_limits(uintptr_t addr) {
    std::uint64_t* allocator_table = reinterpret_cast<uint64_t*>(addr);
    allocator_table[9] *= 3;
    allocator_table[10] *= 3;
}

static void follow_and_replace_panic_mode(uintptr_t address) {
    // panic mode is in .data section and has R/W permissions
    // even if this patch "applies" to the code referencing the address,
    // changing panic mode does not require page protection modification

    static constexpr auto MOV_LENGTH = 6;

    debug("Following panic mode address");
    // address ---> mov eax, [rip + panic_offset]
    // 2 bytes mov, 4 bytes offset
    int32_t offset = 0;
    std::memcpy(&offset, (void*)(address + 2), sizeof(offset));
    // expected: base + 0x4658A18
    const auto panic_mode_address = address + MOV_LENGTH + (int64_t)offset;
    debug("Found address: 0x{:08x}", panic_mode_address);
    *(uint32_t*)panic_mode_address = 0x02;
}


void ModEngineBaseExtension::on_attach() {

    // expected: base + 0x465D170
    const auto allocator_table_ds3_aob = util::hex_aob(
        "00 00 00 60 00 00 00 00"
        "00 00 00 60 00 00 00 00"
        "00 00 00 04 00 00 00 00"
        "00 00 10 00 00 00 00 00"
        "00 00 10 00 00 00 00 00"
        "00 00 00 02 00 00 00 00"
        "00 00 00 01 00 00 00 00"
    );

    // expected: base + 0x3b1bb90
    const auto allocator_table_sekiro_aob = util::hex_aob(
        "00 00 10 60 00 00 00 00"
        "00 00 00 60 00 00 00 00"
        "00 00 00 04 00 00 00 00"
        "00 00 10 00 00 00 00 00"
        "00 00 10 00 00 00 00 00"
        "00 00 60 00 00 00 00 00"
        "00 00 00 01 00 00 00 00"
    );

    // expected: base + 0x1ff2a23
    const auto exception_filter_aob = util::hex_aob("cc 48 83 ec 28 48 8d 0d bd ff ff ff e8 ?? ?? ?? ?? 33 c0 48 83 c4 28 c3 cc");
    // expected: base + 0x1777e10
    const auto read_panic_mode_aob = util::hex_aob("48 89 5c 24 08 57 48 83 ec 70 8b 05 ?? ?? ?? ?? 49 8b d9 49 8b f8 83 f8 02 74 3b 44 8b ca 4c 8b c1 48 8d 15 ?? ?? ?? ?? b9 01 00 00 00 e8 ?? ?? ?? ?? 4c 8b c3 48 8b d7 b1 01 e8");

    // increase default heap sizes
    register_patch(DS3, allocator_table_ds3_aob, increase_fmod_allocation_limits, PATCH_MEM_DATA);
    register_patch(SEKIRO, allocator_table_sekiro_aob, increase_fmod_allocation_limits, PATCH_MEM_DATA);

    // nop call to SetUnhandledExceptionFilter
    register_patch(DS3, exception_filter_aob, 0x0C, replace_with<uint8_t>({ 0x90, 0x90, 0x90, 0x90, 0x90 }), PATCH_MEM_CODE);

    // change panic mode to RAISE_EXCEPTION_ON_PANIC
    register_patch(DS3, read_panic_mode_aob, 0x0A, follow_and_replace_panic_mode, PATCH_MEM_DATA);

// TODO: Make this a define based feature flag?
#if 0
    if (kiero::init(kiero::RenderType::D3D11) == kiero::Status::Success) {
        info("Initialized overlay hooks");
        kiero::bind(8, (void**)&original_D3D11Present, (void*)hooked_D3D11Present);
    } else {
        info("Failed to initialize overlay hooks");
    }
#endif

    const auto dinput8_path = util::system_directory() / "dinput8.dll";

    register_hook(ALL, hooked_DirectInput8Create, dinput8_path.wstring(), "DirectInput8Create", DirectInput8Create);

#if 0
    lifecycle::on_frame.connect(m_render_overlay_cb);
#endif
}

void ModEngineBaseExtension::on_detach() {
#if 0
    lifecycle::on_frame.disconnect(m_render_overlay_cb);
#endif
}

}
