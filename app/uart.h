#pragma once

#include <cstddef>
#include <cstdint>

void uart_start();

// All-or-nothing: the whole message is queued or counted as dropped.
void uart_send(uint8_t const* data, size_t length);
