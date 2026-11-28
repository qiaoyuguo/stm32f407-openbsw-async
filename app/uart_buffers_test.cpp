#include "uart_buffers.h"

#include <cstdio>

int main()
{
    UartBuffers buffers;
    uint8_t byte = 0;
    if (buffers.take_rx(byte) || buffers.take_tx(byte)) return 1;

    for (unsigned i = 0; i < 128; ++i) buffers.receive(static_cast<uint8_t>(i));
    buffers.receive(0xFF);
    for (unsigned i = 0; i < 64; ++i) {
        if (!buffers.take_rx(byte) || byte != i) return 2;
    }
    for (unsigned i = 0; i < 64; ++i) buffers.receive(static_cast<uint8_t>(i));
    for (unsigned i = 64; i < 128; ++i) {
        if (!buffers.take_rx(byte) || byte != i) return 3;
    }
    for (unsigned i = 0; i < 64; ++i) {
        if (!buffers.take_rx(byte) || byte != i) return 4;
    }
    if (buffers.take_rx(byte) || buffers.stats().rx_dropped != 1) return 5;

    uint8_t data[256];
    for (unsigned i = 0; i < 256; ++i) data[i] = static_cast<uint8_t>(i);
    if (!buffers.send(data, sizeof(data))) return 6;
    if (buffers.send(data, 2) || buffers.stats().tx_dropped != 2) return 7;
    if (buffers.tx_available() != 0) return 13;
    buffers.drop_tx(4);
    if (buffers.stats().tx_dropped != 6) return 14;
    for (unsigned i = 0; i < 128; ++i) {
        if (!buffers.take_tx(byte) || byte != data[i]) return 8;
    }
    if (!buffers.send(data, 128)) return 9;
    for (unsigned i = 128; i < 256; ++i) {
        if (!buffers.take_tx(byte) || byte != data[i]) return 10;
    }
    for (unsigned i = 0; i < 128; ++i) {
        if (!buffers.take_tx(byte) || byte != data[i]) return 11;
    }
    buffers.record_error();
    if (buffers.take_tx(byte) || buffers.stats().uart_errors != 1) return 12;

    std::puts("UART buffer tests passed");
    return 0;
}
