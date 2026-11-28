#include <stdint.h>

extern uint32_t _stack_top, _data_load, _data_start, _data_end, _bss_start, _bss_end;
extern void __libc_init_array(void);
extern int main(void);
extern void SVC_Handler(void);
extern void PendSV_Handler(void);
extern void SysTick_Handler(void);
extern void UART5_IRQHandler(void);

static void default_handler(void)
{
    for (;;) {}
}

void _init(void) {}

void reset_handler(void)
{
    uint32_t *src = &_data_load;
    for (uint32_t *dst = &_data_start; dst < &_data_end;) *dst++ = *src++;
    for (uint32_t *dst = &_bss_start; dst < &_bss_end;) *dst++ = 0;
    *(volatile uint32_t *)0xE000ED88U |= 0xFU << 20;
    *(volatile uint32_t *)0xE000ED08U = 0x08000000U;
    __asm volatile("dsb\nisb" ::: "memory");
    __libc_init_array();
    (void)main();
    default_handler();
}

__attribute__((section(".isr_vector"), used))
void (*const vectors[])(void) = {
    (void (*)(void))(&_stack_top), reset_handler,
    default_handler, default_handler, default_handler, default_handler,
    default_handler, 0, 0, 0, 0, SVC_Handler, default_handler, 0,
    PendSV_Handler, SysTick_Handler,
    [16 ... 68] = default_handler,
    UART5_IRQHandler,
    [70 ... 97] = default_handler
};
