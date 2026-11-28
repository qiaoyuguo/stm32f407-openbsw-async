#pragma once

#include "messages.h"

// Runs a 3-point calibration on TASK_TOUCH, then polls the panel every 20 ms.
// Presses are posted to TASK_LED with `on_press` (calibrated screen coordinates);
// `on_calibrated` is posted to TASK_LED once calibration succeeds.
void touch_start(Payload::Handler on_press, Payload::Handler on_calibrated);
