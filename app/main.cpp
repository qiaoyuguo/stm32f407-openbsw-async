#include "board/f407/board.h"
#include "display.h"
#include "interaction.h"
#include "messages.h"
#include "text_buffer.h"
#include "touch.h"
#include "uart.h"

#include <async/Async.h>
#include <async/AsyncBinding.h>

namespace {
using Adapter = async::AsyncBinding::AdapterType;
Adapter::IdleTask<1024> idle_task("idle");
Adapter::TimerTask<1024> timer_task("timer");
Adapter::Task<TASK_UART, 2048> uart_task("uart");
Adapter::Task<TASK_DISPLAY, 2048> display_task("display");
Adapter::Task<TASK_TOUCH, 2048> touch_task("touch");
Adapter::Task<TASK_LED, 2048> led_task("led");

constexpr uint32_t kLedTickMs = 50U;
char const* const kMessages[] = {
    "message: async runnables run in their own task",
    "message: LED, UART and display are separate tasks",
    "message: touch events are queued, not called inline",
};

// Owned by TASK_LED: only led_tick and handle_touch touch these.
InteractionState state;
uint32_t led_elapsed_ms = 0;
uint32_t led_step = 0;

void draw_frame(Payload const& payload)
{
    display_draw_frame(payload.state);
}

void init_display(Payload const&)
{
    display_init();
}

void post_frame()
{
    Payload payload{};
    payload.handler = draw_frame;
    payload.state = state;
    post(TASK_DISPLAY, payload);
}

void log_event()
{
    TextBuffer text;
    text.text("[touch] ");
    switch (state.event) {
    case InteractionEvent::Faster:
        text.text("faster period=");
        text.number(static_cast<int32_t>(state.period_ms));
        text.text("ms");
        break;
    case InteractionEvent::Slower:
        text.text("slower period=");
        text.number(static_cast<int32_t>(state.period_ms));
        text.text("ms");
        break;
    case InteractionEvent::Mode:
        text.text(state.alternating ? "mode=alternate" : "mode=single");
        break;
    case InteractionEvent::Message:
        text.text(kMessages[state.event_number % 3]);
        break;
    case InteractionEvent::Ready:
        break;
    }
    text.text("\r\n");
    uart_send(text.data(), text.size());
}

void handle_touch(Payload const& payload)
{
    if (!apply_touch(state, payload.point)) return;
    log_event();
    post_frame();
}

void handle_calibrated(Payload const&)
{
    post_frame();
}

class LedTick : public async::IRunnable {
public:
    void execute() override
    {
        if (!tick_due(led_elapsed_ms, state.period_ms, kLedTickMs)) return;
        ++led_step;
        board_set_leds(led_mask(state.alternating, led_step));
    }
};

LedTick led_tick;
async::TimeoutType led_timeout;

void start_app()
{
    Payload init{};
    init.handler = init_display;
    post(TASK_DISPLAY, init);

    uart_start();
    async::scheduleAtFixedRate(TASK_LED, led_tick, led_timeout, kLedTickMs, async::TimeUnit::MILLISECONDS);
    touch_start(handle_touch, handle_calibrated);
}
}

int main()
{
    board_init();
    Adapter::run(Adapter::StartAppFunctionType::create<&start_app>());
    board_assert_failed();
}
