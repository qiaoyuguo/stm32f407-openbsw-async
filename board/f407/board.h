#pragma once

#ifdef __cplusplus
extern "C" {
#endif
void board_init(void);
void board_set_leds(unsigned mask);
void board_delay_ms(unsigned ms);
void board_assert_failed(void);
#ifdef __cplusplus
}
#endif
