#pragma once

#include <etl/queue.h>

#include <cstddef>
#include <cstdint>

class UartBuffers {
public:
    struct Stats {
        uint32_t rx_dropped;
        uint32_t tx_dropped;
        uint32_t uart_errors;
    };

    void receive(uint8_t byte)
    {
        if (rx_.full()) {
            ++stats_.rx_dropped;
        } else {
            rx_.push(byte);
        }
    }

    bool take_rx(uint8_t& byte)
    {
        if (rx_.empty()) return false;
        byte = rx_.front();
        rx_.pop();
        return true;
    }

    bool has_rx() const { return !rx_.empty(); }

    bool send(uint8_t const* data, size_t length)
    {
        if (length > tx_.available()) {
            stats_.tx_dropped += static_cast<uint32_t>(length);
            return false;
        }
        for (size_t i = 0; i < length; ++i) tx_.push(data[i]);
        return true;
    }

    size_t tx_available() const { return tx_.available(); }
    void drop_tx(size_t length) { stats_.tx_dropped += static_cast<uint32_t>(length); }

    bool take_tx(uint8_t& byte)
    {
        if (tx_.empty()) return false;
        byte = tx_.front();
        tx_.pop();
        return true;
    }

    void record_error() { ++stats_.uart_errors; }
    Stats stats() const { return stats_; }

private:
    etl::queue<uint8_t, 128> rx_;
    etl::queue<uint8_t, 256> tx_;
    Stats stats_{};
};
