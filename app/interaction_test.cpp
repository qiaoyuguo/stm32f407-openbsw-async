#include "interaction.h"

#include <cstdio>

int main()
{
    TouchCalibration calibration;
    if (calibration.set({100, 100}, {200, 200}, {300, 300})) return 1;
    if (!calibration.set({3800, 400}, {3800, 3600}, {300, 400})) return 2;
    TouchPoint p = calibration.map({2050, 2000});
    if (p.x != 120 || p.y != 160) return 3;
    p = calibration.map({3800, 3600});
    if (p.x != 220 || p.y != 20) return 4;

    InteractionState state;
    if (apply_touch(state, {120, 110}) || state.event_number != 0) return 5;
    for (unsigned i = 0; i < 10; ++i) apply_touch(state, {10, 100});
    if (state.period_ms != 100 || state.event != InteractionEvent::Faster) return 6;
    for (unsigned i = 0; i < 30; ++i) apply_touch(state, {229, 144});
    if (state.period_ms != 2000 || state.event != InteractionEvent::Slower) return 7;
    apply_touch(state, {10, 155});
    if (!state.alternating || state.event != InteractionEvent::Mode) return 8;
    apply_touch(state, {125, 155});
    if (state.event != InteractionEvent::Message || state.event_number != 42) return 9;
    if (apply_touch(state, {125, 200})) return 10;

    uint32_t elapsed = 0;
    for (unsigned i = 0; i < 9; ++i) {
        if (tick_due(elapsed, 500, 50)) return 11;
    }
    if (!tick_due(elapsed, 500, 50) || elapsed != 0) return 12;
    if (led_mask(false, 0) != 0 || led_mask(false, 1) != 1) return 13;
    if (led_mask(true, 0) != 2 || led_mask(true, 1) != 1) return 14;
    std::puts("Interaction tests passed");
    return 0;
}
