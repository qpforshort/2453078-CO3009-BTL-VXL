#ifndef CO3009_APP_IO_H
#define CO3009_APP_IO_H
#include "global.h"

/* Interface only: no hardware implementation or guessed electrical values.
 * Button bit i means one debounced press of Button i, NOT an electrical level.
 * Take consumes ALL pending edges once; adapter must not repeat a held key.
 * All functions run in main/task context and must return promptly.
 */
uint8_t buttons_take_press(void);
void traffic_set(uint8_t road, LightColor color); /* road 0 / 1; logical colors */
void lcd_show(const AppState *view); /* Adapter decides layout/type/address. */
#endif
