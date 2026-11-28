#pragma once

#include <stdint.h>

typedef int32_t OldIntEnabledStatusValueType;

static inline uint32_t getOldIntEnabledStatusValueAndSuspendAllInterrupts(void)
{
    uint32_t primask;
    __asm volatile("mrs %0, primask\ncpsid i" : "=r"(primask) :: "memory");
    return primask;
}

static inline void resumeAllInterrupts(uint32_t primask)
{
    __asm volatile("msr primask, %0" :: "r"(primask) : "memory");
}
