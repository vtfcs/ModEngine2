#include "modengine/ext/profiling/main_loop.h"
#include "modengine/util/platform.h"

#include <spdlog/spdlog.h>

namespace modengine::ext {

static constexpr ptrdiff_t HARD_OFFSET_MAIN_LOOP = 0xEDAADC;

using namespace spdlog;
Hook<decltype(&tMainLoop)>* hooked_MainLoop = new Hook<decltype(&tMainLoop)>(util::rva2addr(HARD_OFFSET_MAIN_LOOP), tMainLoop);

INT __cdecl tMainLoop(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
//    OPTICK_FRAME("MainThread");
    return hooked_MainLoop->original(a, b, c, d);
}

}