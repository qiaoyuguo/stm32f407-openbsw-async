#include "touch.h"

#include "display.h"
#include "gpio.h"
#include "text_buffer.h"
#include "uart.h"

#include <async/Async.h>
#include <async/AsyncBinding.h>

namespace {
// XPT2046 on bit-banged SPI: CS=PB0, MOSI=PB1, MISO=PB2, CLK=PA5, PENIRQ=PF11 (low while touched).
constexpr unsigned kCs = 0U;
constexpr unsigned kMosi = 1U;
constexpr unsigned kMiso = 2U;
constexpr unsigned kClk = 5U;
constexpr unsigned kPen = 11U;

constexpr uint32_t kPollMs = 20U;
constexpr int32_t kSamples = 4;
constexpr uint8_t kCmdX = 0xD0U;
constexpr uint8_t kCmdY = 0x90U;

// Screen positions of the calibration squares: top-left, top-right, bottom-left.
constexpr TouchPoint kTargets[3] = {{20, 20}, {220, 20}, {20, 300}};

struct TouchState {
    Payload::Handler on_press = nullptr;
    Payload::Handler on_calibrated = nullptr;
    TouchCalibration calibration;
    bool calibrated = false;
    unsigned target = 0;
    TouchPoint samples[3]{};
    uint8_t pressed_polls = 0;
    bool down = false;
};

TouchState state;
async::TimeoutType poll_timeout;

void say(char const* line)
{
    TextBuffer text;
    text.text(line);
    text.text("\r\n");
    uart_send(text.data(), text.size());
}

void say_point(char const* line, TouchPoint point)
{
    TextBuffer text;
    text.text(line);
    text.number(point.x);
    text.text(",");
    text.number(point.y);
    text.text("\r\n");
    uart_send(text.data(), text.size());
}

void clock_pulse()
{
    gpio::write(gpio::PORT_A, kClk, true);
    gpio::write(gpio::PORT_A, kClk, false);
}

// Sends an 8-bit command, then reads 16 clocks; the 12-bit result is in bits 14..3.
uint32_t transfer(uint8_t command)
{
    gpio::write(gpio::PORT_B, kCs, false);
    for (int bit = 7; bit >= 0; --bit) {
        gpio::write(gpio::PORT_B, kMosi, ((command >> bit) & 1U) != 0U);
        clock_pulse();
    }
    uint32_t raw = 0;
    for (int i = 0; i < 16; ++i) {
        gpio::write(gpio::PORT_A, kClk, true);
        raw = (raw << 1) | (gpio::read(gpio::PORT_B, kMiso) ? 1U : 0U);
        gpio::write(gpio::PORT_A, kClk, false);
    }
    gpio::write(gpio::PORT_B, kCs, true);
    return (raw >> 3) & 0xFFFU;
}

TouchPoint read_raw()
{
    int32_t x = 0;
    int32_t y = 0;
    for (int32_t i = 0; i < kSamples; ++i) {
        x += static_cast<int32_t>(transfer(kCmdX));
        y += static_cast<int32_t>(transfer(kCmdY));
    }
    return {x / kSamples, y / kSamples};
}

void draw_target(Payload const& payload)
{
    display_draw_target(payload.value, payload.point);
}

void post_target()
{
    Payload payload{};
    payload.handler = draw_target;
    payload.point = kTargets[state.target];
    payload.value = state.target;
    post(TASK_DISPLAY, payload);
}

void post_to_led(Payload::Handler handler, TouchPoint point)
{
    Payload payload{};
    payload.handler = handler;
    payload.point = point;
    post(TASK_LED, payload);
}

void on_pressed(TouchPoint raw)
{
    if (state.calibrated) {
        post_to_led(state.on_press, state.calibration.map(raw));
        return;
    }

    state.samples[state.target] = raw;
    say_point("[touch] calib raw=", raw);
    ++state.target;
    if (state.target < 3) {
        post_target();
        return;
    }

    state.target = 0;
    if (!state.calibration.set(state.samples[0], state.samples[1], state.samples[2])) {
        say("[touch] calibration degenerate, retry");
        post_target();
        return;
    }
    state.calibrated = true;
    say("[touch] calibrated");
    post_to_led(state.on_calibrated, TouchPoint{});
}

class Poll : public async::IRunnable {
public:
    void execute() override
    {
        bool const pen_down = !gpio::read(gpio::PORT_F, kPen);
        if (!pen_down) {
            state.pressed_polls = 0;
            state.down = false;
            return;
        }
        // Two consecutive low readings count as a press; the edge fires once per press.
        if (state.pressed_polls < 2) ++state.pressed_polls;
        if (state.pressed_polls < 2 || state.down) return;
        state.down = true;
        on_pressed(read_raw());
    }
};

Poll poll;
}

void touch_start(Payload::Handler on_press, Payload::Handler on_calibrated)
{
    state.on_press = on_press;
    state.on_calibrated = on_calibrated;

    gpio::enable_ahb1(0);
    gpio::enable_ahb1(1);
    gpio::enable_ahb1(5);

    gpio::configure(gpio::PORT_A, kClk, gpio::Mode::Output, gpio::Pull::None);
    gpio::write(gpio::PORT_A, kClk, false);
    gpio::configure(gpio::PORT_B, kCs, gpio::Mode::Output, gpio::Pull::None);
    gpio::write(gpio::PORT_B, kCs, true);
    gpio::configure(gpio::PORT_B, kMosi, gpio::Mode::Output, gpio::Pull::None);
    gpio::write(gpio::PORT_B, kMosi, false);
    gpio::configure(gpio::PORT_B, kMiso, gpio::Mode::Input, gpio::Pull::None);
    gpio::configure(gpio::PORT_F, kPen, gpio::Mode::Input, gpio::Pull::Up);

    say("[touch] tap the 3 squares to calibrate");
    post_target();
    async::scheduleAtFixedRate(TASK_TOUCH, poll, poll_timeout, kPollMs, async::TimeUnit::MILLISECONDS);
}
