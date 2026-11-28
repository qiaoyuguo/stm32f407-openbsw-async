#include <FreeRTOS.h>
#include <task.h>

extern "C" void board_assert_failed(void);
extern "C" void vApplicationStackOverflowHook(TaskHandle_t, char*)
{
    board_assert_failed();
}
