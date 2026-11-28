#pragma once

#include <cstddef>
#include <cstdint>

class TextBuffer {
public:
    void text(char const* s)
    {
        while (*s != '\0') put(*s++);
    }

    void number(int32_t value)
    {
        if (value < 0) {
            put('-');
            unsigned_number(static_cast<uint32_t>(-static_cast<int64_t>(value)));
        } else {
            unsigned_number(static_cast<uint32_t>(value));
        }
    }

    void hex(uint32_t value)
    {
        text("0x");
        for (int shift = 4; shift >= 0; shift -= 4) {
            uint32_t const nibble = (value >> shift) & 0xFU;
            put(static_cast<char>(nibble < 10U ? '0' + nibble : 'A' + nibble - 10U));
        }
    }

    uint8_t const* data() const { return reinterpret_cast<uint8_t const*>(buffer_); }
    size_t size() const { return length_; }

private:
    void unsigned_number(uint32_t value)
    {
        char digits[10];
        size_t count = 0;
        do {
            digits[count++] = static_cast<char>('0' + value % 10U);
            value /= 10U;
        } while (value != 0U);
        while (count != 0U) put(digits[--count]);
    }

    void put(char c)
    {
        if (length_ < sizeof(buffer_)) buffer_[length_++] = c;
    }

    char buffer_[128];
    size_t length_ = 0;
};
