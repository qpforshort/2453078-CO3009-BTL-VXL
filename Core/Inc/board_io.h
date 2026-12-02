#ifndef BOARD_IO_H
#define BOARD_IO_H
#include "board_config.h"
/* Main-context state, also readable in the debugger. No ISR writes. */
extern volatile uint8_t board_raw_buttons, board_last_press, board_ready;
extern volatile uint8_t board_last_long; /* Last diagnostic long-press bit mask. */
extern volatile uint8_t diag_request, diag_road, diag_bits;
extern volatile AppState board_lcd_view; /* Latest FSM snapshot for the display. */
uint8_t board_config_valid(const BoardConfig *config);
void board_io_init(const BoardConfig *config);
void board_poll(uint32_t now);
void board_diagnostic(void);
uint8_t board_take_long_press(void);
/* Hardware boundary, implemented by board_port.c or the host harness. */
uint8_t board_read_buttons(void);
void board_write_lamp(uint8_t road, uint8_t bits);
void board_blink(void);
void board_blink_slow(void);
#endif
