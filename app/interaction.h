#pragma once

#include <cstdint>

struct TouchPoint {
    int32_t x;
    int32_t y;
};

class TouchCalibration {
public:
    bool set(TouchPoint a, TouchPoint b, TouchPoint c)
    {
        a_ = a;
        b_ = b;
        c_ = c;
        determinant_ = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        return determinant_ > 100000 || determinant_ < -100000;
    }

    TouchPoint map(TouchPoint p) const
    {
        int64_t const dx = p.x - a_.x;
        int64_t const dy = p.y - a_.y;
        int64_t const u = dx * (c_.y - a_.y) - dy * (c_.x - a_.x);
        int64_t const v = (b_.x - a_.x) * dy - (b_.y - a_.y) * dx;
        return {static_cast<int32_t>(20 + 200 * u / determinant_),
                static_cast<int32_t>(20 + 280 * v / determinant_)};
    }

private:
    TouchPoint a_{}, b_{}, c_{};
    int32_t determinant_ = 0;
};

enum class InteractionEvent : uint8_t { Ready, Faster, Slower, Mode, Message };

struct InteractionState {
    uint32_t period_ms = 500;
    uint32_t led_steps = 0;
    uint32_t event_number = 0;
    bool alternating = false;
    InteractionEvent event = InteractionEvent::Ready;
};

// Accumulates elapsed time and reports true once per period.
inline bool tick_due(uint32_t& elapsed_ms, uint32_t period_ms, uint32_t tick_ms)
{
    elapsed_ms += tick_ms;
    if (elapsed_ms < period_ms) return false;
    elapsed_ms = 0;
    return true;
}

// Bit 0 is LED0 (PE3), bit 1 is LED1 (PE4).
inline unsigned led_mask(bool alternating, uint32_t step)
{
    if (alternating) return (step & 1U) != 0U ? 1U : 2U;
    return (step & 1U) != 0U ? 1U : 0U;
}

inline bool apply_touch(InteractionState& state, TouchPoint point)
{
    if (point.y >= 100 && point.y < 145) {
        if (point.x >= 10 && point.x < 115) {
            if (state.period_ms > 100) state.period_ms -= 100;
            state.event = InteractionEvent::Faster;
        } else if (point.x >= 125 && point.x < 230) {
            if (state.period_ms < 2000) state.period_ms += 100;
            state.event = InteractionEvent::Slower;
        } else {
            return false;
        }
    } else if (point.y >= 155 && point.y < 200) {
        if (point.x >= 10 && point.x < 115) {
            state.alternating = !state.alternating;
            state.event = InteractionEvent::Mode;
        } else if (point.x >= 125 && point.x < 230) {
            state.event = InteractionEvent::Message;
        } else {
            return false;
        }
    } else {
        return false;
    }
    ++state.event_number;
    return true;
}
