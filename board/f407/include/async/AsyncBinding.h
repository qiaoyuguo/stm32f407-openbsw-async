#pragma once

#include <async/FreeRtosAdapter.h>

namespace async {
struct NoContextHook {
    static void enterTask(size_t) {}
    static void leaveTask(size_t) {}
    static void enterIsrGroup(size_t) {}
    static void leaveIsrGroup(size_t) {}
};

struct AsyncBinding : Config {
    static size_t const WAIT_EVENTS_TICK_COUNT = 100U;
    using AdapterType = FreeRtosAdapter<AsyncBinding>;
    using ContextHookType = NoContextHook;
};
using AsyncBindingType = AsyncBinding;
}
