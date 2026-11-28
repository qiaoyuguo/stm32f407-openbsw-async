#include "uart.h"
#include "uart_buffers.h"

#include "board/f407/board.h"

#include <async/Async.h>
#include <async/Config.h>
#include <async/Hook.h>
#include <async/Lock.h>

#include <FreeRTOS.h>

#include <cstdint>

namespace {
volatile uint32_t& reg32(uint32_t address)
{
    return *reinterpret_cast<volatile uint32_t*>(address);
}

volatile uint8_t& reg8(uint32_t address)
{
    return *reinterpret_cast<volatile uint8_t*>(address);
}

constexpr uint32_t RCC_AHB1ENR = 0x40023830U;
constexpr uint32_t RCC_APB1ENR = 0x40023840U;
constexpr uint32_t GPIOC = 0x40020800U;
constexpr uint32_t GPIOD = 0x40020C00U;
constexpr uint32_t UART5 = 0x40005000U;
constexpr uint32_t UART_SR = UART5;
constexpr uint32_t UART_DR = UART5 + 0x04U;
constexpr uint32_t UART_BRR = UART5 + 0x08U;
constexpr uint32_t UART_CR1 = UART5 + 0x0CU;
constexpr uint32_t UART_CR2 = UART5 + 0x10U;
constexpr uint32_t UART_CR3 = UART5 + 0x14U;
constexpr uint32_t UART5_IRQ = 53U;
constexpr uint32_t RXNE = 1U << 5;
constexpr uint32_t TXE = 1U << 7;
constexpr uint32_t RX_ERRORS = 0x0FU;
constexpr uint32_t CORRUPT_DATA = 0x07U;
constexpr uint32_t TXEIE = 1U << 7;

UartBuffers buffers;
bool receive_pending = false;
async::TimeoutType receive_timeout;

void send(uint8_t const* data, size_t length)
{
    async::Lock lock;
    buffers.send(data, length);
    reg32(UART_CR1) |= TXEIE;
}

class ReceiveWork : public async::IRunnable {
public:
    void execute() override
    {
        for (size_t i = 0; i < 32U; ++i) {
            uint8_t byte;
            {
                async::Lock lock;
                if (!buffers.take_rx(byte)) {
                    receive_pending = false;
                    return;
                }
            }
            send(&byte, 1);
        }
        {
            async::Lock lock;
            if (!buffers.has_rx()) {
                receive_pending = false;
                return;
            }
        }
        async::schedule(TASK_UART, *this, receive_timeout, 1U, async::TimeUnit::MILLISECONDS);
    }
};

ReceiveWork receive_work;

void append_text(char* message, size_t capacity, size_t& length, char const* text)
{
    while (*text != '\0') {
        if (length == capacity) board_assert_failed();
        message[length++] = *text++;
    }
}

void append_number(char* message, size_t capacity, size_t& length, uint32_t number)
{
    char digits[10];
    size_t count = 0;
    do {
        digits[count++] = static_cast<char>('0' + number % 10U);
        number /= 10U;
    } while (number != 0U);
    while (count != 0U) {
        if (length == capacity) board_assert_failed();
        message[length++] = digits[--count];
    }
}

class StatusWork : public async::IRunnable {
public:
    void execute() override
    {
        UartBuffers::Stats stats;
        {
            async::Lock lock;
            stats = buffers.stats();
        }
        char message[96];
        size_t length = 0;
        append_text(message, sizeof(message), length, "\r\nstatus rx_dropped=");
        append_number(message, sizeof(message), length, stats.rx_dropped);
        append_text(message, sizeof(message), length, " tx_dropped=");
        append_number(message, sizeof(message), length, stats.tx_dropped);
        append_text(message, sizeof(message), length, " uart_errors=");
        append_number(message, sizeof(message), length, stats.uart_errors);
        append_text(message, sizeof(message), length, "\r\n");
        send(reinterpret_cast<uint8_t const*>(message), length);
    }
};

StatusWork status_work;
async::TimeoutType status_timeout;

void init_uart_hardware()
{
    reg32(RCC_AHB1ENR) |= (1U << 2) | (1U << 3);
    uint32_t const ahb_clock_enabled = reg32(RCC_AHB1ENR);
    (void)ahb_clock_enabled;
    reg32(RCC_APB1ENR) |= 1U << 20;
    uint32_t const apb_clock_enabled = reg32(RCC_APB1ENR);
    (void)apb_clock_enabled;

    reg32(GPIOC) = (reg32(GPIOC) & ~(3U << 24)) | (2U << 24);
    reg32(GPIOC + 0x04U) &= ~(1U << 12);
    reg32(GPIOC + 0x08U) = (reg32(GPIOC + 0x08U) & ~(3U << 24)) | (2U << 24);
    reg32(GPIOC + 0x24U) = (reg32(GPIOC + 0x24U) & ~(0xFU << 16)) | (8U << 16);
    reg32(GPIOD) = (reg32(GPIOD) & ~(3U << 4)) | (2U << 4);
    reg32(GPIOD + 0x0CU) = (reg32(GPIOD + 0x0CU) & ~(3U << 4)) | (1U << 4);
    reg32(GPIOD + 0x20U) = (reg32(GPIOD + 0x20U) & ~(0xFU << 8)) | (8U << 8);

    reg32(UART_CR1) = 0;
    reg32(UART_CR2) = 0;
    reg32(UART_CR3) = 1U;
    reg32(UART_BRR) = 139U; // 16 MHz APB1 / 115200 baud
    reg8(0xE000E400U + UART5_IRQ) = static_cast<uint8_t>(
        configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8U - configPRIO_BITS));
    reg32(0xE000E280U + (UART5_IRQ / 32U) * 4U) = 1U << (UART5_IRQ % 32U);
    reg32(UART_CR1) = (1U << 13) | (1U << 8) | (1U << 5) | (1U << 3) | (1U << 2);
    reg32(0xE000E100U + (UART5_IRQ / 32U) * 4U) = 1U << (UART5_IRQ % 32U);
}

class InitWork : public async::IRunnable {
public:
    void execute() override
    {
        init_uart_hardware();
        async::scheduleAtFixedRate(
            TASK_UART, status_work, status_timeout, 5U, async::TimeUnit::SECONDS);
        static uint8_t const banner[] = "UART5 async ready\r\n";
        send(banner, sizeof(banner) - 1U);
    }
};

InitWork init_work;
}

void uart_send(uint8_t const* data, size_t length)
{
    send(data, length);
}

void uart_start()
{
    // The IRQ must not be enabled until the scheduler is actually running.
    async::execute(TASK_UART, init_work);
}

extern "C" void UART5_IRQHandler()
{
    asyncEnterIsrGroup(ISR_GROUP_UART);
    uint32_t const status = reg32(UART_SR);
    if ((status & (RXNE | RX_ERRORS)) != 0U) {
        uint8_t const byte = static_cast<uint8_t>(reg32(UART_DR));
        if ((status & RX_ERRORS) != 0U) buffers.record_error();
        if ((status & RXNE) != 0U && (status & CORRUPT_DATA) == 0U) {
            buffers.receive(byte);
            if (!receive_pending) {
                receive_pending = true;
                async::execute(TASK_UART, receive_work);
            }
        }
    }
    if ((status & TXE) != 0U && (reg32(UART_CR1) & TXEIE) != 0U) {
        uint8_t byte;
        if (buffers.take_tx(byte)) {
            reg32(UART_DR) = byte;
        } else {
            reg32(UART_CR1) &= ~TXEIE;
        }
    }
    asyncLeaveIsrGroup(ISR_GROUP_UART);
}
