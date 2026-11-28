#include "board.h"
#include <stdint.h>

#define REG32(address) (*(volatile uint32_t *)(address))
#define RCC_AHB1ENR REG32(0x40023830U)
#define RCC_APB1ENR REG32(0x40023840U)
#define GPIOE_MODER REG32(0x40021000U)
#define GPIOE_ODR REG32(0x40021014U)
#define GPIOE_BSRR REG32(0x40021018U)
#define GPIOG_MODER REG32(0x40021800U)
#define GPIOG_BSRR REG32(0x40021818U)
#define TIM2_CR1 REG32(0x40000000U)
#define TIM2_EGR REG32(0x40000014U)
#define TIM2_CNT REG32(0x40000024U)
#define TIM2_PSC REG32(0x40000028U)
#define TIM2_ARR REG32(0x4000002CU)

void board_init(void)
{
    RCC_AHB1ENR |= (1U << 4) | (1U << 6);
    (void)RCC_AHB1ENR;
    GPIOE_BSRR = (1U << 3) | (1U << 4);
    GPIOG_BSRR = 1U << 9;
    GPIOE_MODER = (GPIOE_MODER & ~((3U << 6) | (3U << 8))) | (1U << 6) | (1U << 8);
    GPIOG_MODER = (GPIOG_MODER & ~(3U << 18)) | (1U << 18);

    RCC_APB1ENR |= 1U;
    (void)RCC_APB1ENR;
    TIM2_CR1 = 0;
    TIM2_PSC = 15U;
    TIM2_ARR = UINT32_MAX;
    TIM2_EGR = 1U;
    TIM2_CNT = 0;
    TIM2_CR1 = 1U;
}

void board_set_leds(unsigned mask)
{
    GPIOE_BSRR = ((mask & 1U) ? (1U << 19) : (1U << 3))
        | ((mask & 2U) ? (1U << 20) : (1U << 4));
    GPIOG_BSRR = (mask & 4U) ? (1U << 25) : (1U << 9);
}

uint32_t getSystemTimeUs32Bit(void)
{
    return TIM2_CNT;
}

void board_delay_ms(unsigned ms)
{
    uint32_t const start = TIM2_CNT;
    while (TIM2_CNT - start < ms * 1000U) {}
}

void board_assert_failed(void)
{
    __asm volatile("cpsid i" ::: "memory");
    for (;;) {}
}
