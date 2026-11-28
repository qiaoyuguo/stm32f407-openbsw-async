#include "messages.h"

#include <async/Lock.h>

namespace {
class Message : public async::IRunnable {
public:
    void execute() override
    {
        Payload payload;
        {
            async::Lock lock;
            payload = this->payload;
            busy = false;
        }
        payload.handler(payload);
    }

    Payload payload{};
    bool busy = false;
};

Message pool[16];
}

bool post(async::ContextType context, Payload const& payload)
{
    Message* slot = nullptr;
    {
        async::Lock lock;
        for (Message& message : pool) {
            if (!message.busy) {
                message.busy = true;
                message.payload = payload;
                slot = &message;
                break;
            }
        }
    }
    if (slot == nullptr) return false;
    async::execute(context, *slot);
    return true;
}
