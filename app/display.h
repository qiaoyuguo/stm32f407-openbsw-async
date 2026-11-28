#pragma once

#include "interaction.h"

void display_init();
void display_draw_frame(InteractionState const& state);
void display_draw_target(unsigned index, TouchPoint point);
