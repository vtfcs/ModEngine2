#include <kiero.h>
#include "base_extension.h"

#include "modengine/util/hex_string.h"
#include "modengine/util/platform.h"
#include "modengine/lifecycle/render.h"
#include <spdlog/spdlog.h>

using namespace spdlog;
namespace modengine::ext {

typedef HRESULT (__cdecl fnDirectInput8Create)(
    HINSTANCE hinst,
    DWORD dwVersion,
    REFIID riidltf,
    LPVOID* ppvOut,
    LPUNKNOWN punkOuter);

static auto hooked_DirectInput8Create = Hook<fnDirectInput8Create>();
static long(__stdcall* original_D3D11Present)(IDXGISwapChain*, UINT, UINT) = nullptr;

static HRESULT __cdecl tDirectInput8Create(
    HINSTANCE hinst,
    DWORD dwVersion,
    REFIID riidltf,
    LPVOID* ppvOut,
    LPUNKNOWN punkOuter)
{
    return hooked_DirectInput8Create.original(hinst, dwVersion, riidltf, ppvOut, punkOuter);
}

static long __stdcall hooked_D3D11Present(IDXGISwapChain* swap_chain, UINT sync_interval, UINT flags)
{
    lifecycle::on_frame.fire(swap_chain, sync_interval, flags);

    return original_D3D11Present(swap_chain, sync_interval, flags);
}

static void increase_fmod_allocation_limits(uintptr_t addr) {
    std::uint64_t* allocator_table = reinterpret_cast<uint64_t*>(addr);
    allocator_table[9] *= 3;
    allocator_table[10] *= 3;
}

using namespace util::scan_pattern_literals;

void ModEngineBaseExtension::panic_mode_patch() {
    // expected: base + 0x1777e10
    const auto read_panic_mode_aob = "48 89 5c 24 08 57 48 83 ec 70 8b 05 ?? ?? ?? ?? 49 8b d9 49 8b f8 83 f8 02 74 3b 44 8b ca 4c 8b c1 48 8d 15 ?? ?? ?? ?? b9 01 00 00 00 e8 ?? ?? ?? ?? 4c 8b c3 48 8b d7 b1 01 e8"_pattern;

    auto callback = +[](uintptr_t addr, void* payload) {
        if (addr) {
            constexpr auto MOV_OPCODE_LENGTH = 2;

            debug("Following panic mode address");
            // address ---> mov eax, [rip + panic_offset]
            // 2 bytes mov, 4 bytes offset
            // expected: base + 0x4658A18
            const auto panic_mode_address = util::get_instruction_relative_address(addr + 0xA, MOV_OPCODE_LENGTH);
            debug("Found address: {:#08x}", panic_mode_address);

            reinterpret_cast<ModEngineBaseExtension*>(payload)->register_patch(ALL, panic_mode_address, replace_with_const<uint32_t, 0x02>(), 0x4, PATCH_MEM_DATA);
        }
    };

    register_scan(DS3, read_panic_mode_aob, ScanFunction { callback, (void*)this });
}


void ModEngineBaseExtension::on_attach() {

    // expected: base + 0x465D170
    const auto allocator_table_ds3_aob =
        "60000000 00000000 "
        "60000000 00000000 "
        "04000000 00000000 "
        "00100000 00000000 "
        "00100000 00000000 "
        "02000000 00000000 "
        "01000000 00000000 "_pattern;

    // expected: base + 0x3b1bb90
    const auto allocator_table_sekiro_aob =
        "60100000 00000000 "
        "60000000 00000000 "
        "04000000 00000000 "
        "00100000 00000000 "
        "00100000 00000000 "
        "00600000 00000000 "
        "01000000 00000000 "_pattern;

    // expected: base + 0x1ff2a23
    const auto exception_filter_aob = "cc 48 83 ec 28 48 8d 0d bd ff ff ff e8 ?? ?? ?? ?? 33 c0 48 83 c4 28 c3 cc"_pattern;

    // expected: base + 0x9b732e
    const auto bonfire_sacrifice_aob = "66 c7 41 10 00 00 48 8b 88 c8 11 00 00 48 85 c9 74 0e ba 08 01 00 00"_pattern;

    // increase default heap sizes
    register_patch(DS3, allocator_table_ds3_aob, 0, LightPatchFunction<increase_fmod_allocation_limits>{}, 88, PATCH_MEM_DATA);
    register_patch(SEKIRO, allocator_table_sekiro_aob, 0, LightPatchFunction<increase_fmod_allocation_limits>{}, 88, PATCH_MEM_DATA);

    // nop call to SetUnhandledExceptionFilter
    register_patch(DS3, exception_filter_aob, 0x0C, replace_with_const<uint8_t, 0x90, 0x90, 0x90, 0x90, 0x90>(), 5, PATCH_MEM_CODE);

    // change panic mode to RAISE_EXCEPTION_ON_PANIC
    panic_mode_patch();

    //register_patch(DS3, bonfire_sacrifice_aob, 0, replace_with_const<uint8_t, 0xC6, 0x41, 0x10, 0x01, 0x90, 0x90>(), 6, PATCH_MEM_CODE);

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

    register_hook(ALL, &hooked_DirectInput8Create, dinput8_path.wstring(), "DirectInput8Create", tDirectInput8Create);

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
