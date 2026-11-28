#pragma once

#include "interaction.h"

#include <async/Async.h>
#include <async/AsyncBinding.h>

#include <cstdint>

struct Payload {
    using Handler = void (*)(Payload const&);
    Handler handler;
    TouchPoint point;
    InteractionState state;
    uint32_t value;
};

// Returns false when the message pool is exhausted and the message is dropped.
bool post(async::ContextType context, Payload const& payload);
