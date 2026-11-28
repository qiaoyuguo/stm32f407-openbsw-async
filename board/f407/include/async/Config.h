#pragma once

#define ASYNC_CONFIG_TICK_IN_US 1000U

#ifndef __ASSEMBLER__
enum {
    TASK_UART = 1,
    TASK_DISPLAY,
    TASK_TOUCH,
    TASK_LED,
    ASYNC_CONFIG_TASK_COUNT
};

enum {
    ISR_GROUP_UART = 0
};
#endif
