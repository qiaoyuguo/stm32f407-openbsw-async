#pragma once

#include <cstdint>

namespace gpio {
constexpr uint32_t PORT_A = 0x40020000U;
constexpr uint32_t PORT_B = 0x40020400U;
constexpr uint32_t PORT_D = 0x40020C00U;
constexpr uint32_t PORT_E = 0x40021000U;
constexpr uint32_t PORT_F = 0x40021400U;
constexpr uint32_t PORT_G = 0x40021800U;
constexpr uint32_t RCC_AHB1ENR = 0x40023830U;
constexpr uint32_t RCC_AHB3ENR = 0x40023838U;

enum class Mode : uint32_t { Input = 0, Output = 1, Alternate = 2 };
enum class Pull : uint32_t { None = 0, Up = 1 };

inline volatile uint32_t& reg(uint32_t address)
{
    return *reinterpret_cast<volatile uint32_t*>(address);
}

inline void enable_ahb1(unsigned bit)
{
    reg(RCC_AHB1ENR) |= 1U << bit;
    uint32_t const readback = reg(RCC_AHB1ENR);
    (void)readback;
}

inline void enable_ahb3(unsigned bit)
{
    reg(RCC_AHB3ENR) |= 1U << bit;
    uint32_t const readback = reg(RCC_AHB3ENR);
    (void)readback;
}

inline void configure(uint32_t port, unsigned pin, Mode mode, Pull pull, unsigned af = 0)
{
    uint32_t const shift2 = pin * 2U;
    reg(port + 0x00U) = (reg(port + 0x00U) & ~(3U << shift2)) | (static_cast<uint32_t>(mode) << shift2);
    reg(port + 0x08U) = (reg(port + 0x08U) & ~(3U << shift2)) | (2U << shift2);
    reg(port + 0x0CU) = (reg(port + 0x0CU) & ~(3U << shift2)) | (static_cast<uint32_t>(pull) << shift2);
    uint32_t const afr = port + (pin < 8U ? 0x20U : 0x24U);
    uint32_t const shift4 = (pin % 8U) * 4U;
    reg(afr) = (reg(afr) & ~(0xFU << shift4)) | (static_cast<uint32_t>(af) << shift4);
}

inline void write(uint32_t port, unsigned pin, bool high)
{
    reg(port + 0x18U) = high ? (1U << pin) : (1U << (pin + 16U));
}

inline bool read(uint32_t port, unsigned pin)
{
    return ((reg(port + 0x10U) >> pin) & 1U) != 0U;
}
}
