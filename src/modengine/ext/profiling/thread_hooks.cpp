#include "modengine/ext/profiling/thread_hooks.h"
#include "modengine/util/platform.h"

#include <spdlog/spdlog.h>

namespace modengine::ext {

static constexpr ptrdiff_t HARD_OFFSET_THREAD_HANDLER = 0x17FD480;

using namespace spdlog;
Hook<fnDLThreadHandler>* hooked_DLThreadHandler = new Hook<fnDLThreadHandler>(util::rva2addr(HARD_OFFSET_THREAD_HANDLER), tDLThreadHandler);

INT __cdecl tDLThreadHandler(DLThread* thread)
{
    info("Thread created: {} (id: {})", thread->name().str(), thread->thread_id());
    //    OPTICK_THREAD(thread->name().str())
    return hooked_DLThreadHandler->original(thread);
}

}