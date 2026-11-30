#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H
#include <stdint.h>
#include "global.h"
/* UNKNOWN is intentional. Replace only with measured kit values.
 * Lamp encoding: bit 0 = signal A, bit 1 = signal B. Columns RED/GREEN/AMBER.
 * Pressed level: 0 or 1, one entry per BTN_1..BTN_USER.
 * LED blink toggles electrical levels and needs no active-level assumption. */
#define BOARD_UNKNOWN 255U
#define BOARD_DEBOUNCE_TICKS 3U /* Proposed 30 ms; validate on hardware. */
typedef struct {
    uint8_t confirmed;
    uint8_t pressed[BUTTON_COUNT];
    uint8_t lamps[2][COLOR_COUNT];
} BoardConfig;
static const BoardConfig BOARD_CONFIG = {
    0U, {255U,255U,255U,255U,255U},
    {{255U,255U,255U},{255U,255U,255U}}
};
#endif
