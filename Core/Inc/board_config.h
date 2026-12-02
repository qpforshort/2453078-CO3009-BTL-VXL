#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H
#include <stdint.h>
#include "global.h"
/* Lamp encoding: bit 0 = signal A, bit 1 = signal B. Columns RED/GREEN/AMBER.
 * Pressed level: 0 or 1; BTN_USER may learn its level from idle on boot.
 * LED blink toggles electrical levels and needs no active-level assumption. */
#define BOARD_UNKNOWN 255U
#define BOARD_PRESS_FROM_IDLE 2U /* BTN_USER only. Leave USER released at reset. */
#define BOARD_LONG_PRESS_TICKS 80U /* 800 ms after debounced press. */
#define BOARD_DEBOUNCE_TICKS 3U /* Proposed 30 ms; validate on hardware. */
typedef struct {
    uint8_t confirmed;
    uint8_t pressed[BUTTON_COUNT];
    uint8_t lamps[2][COLOR_COUNT];
} BoardConfig;
#if defined(FW_DIAGNOSTIC) && FW_DIAGNOSTIC == 0
/* Course-kit preset: peer report hardware table (PDF pp. 12-14).
 * Both lamps: A/B=11 red, 10 green, 01 amber. Here pack as A+2*B.
 * Enabling this preset is not a measurement on our own assembly. */
static const BoardConfig BOARD_CONFIG = {
    1U, {0U,0U,0U,0U,BOARD_PRESS_FROM_IDLE},
    {{3U,1U,2U},{3U,1U,2U}}
};
#else
static const BoardConfig BOARD_CONFIG = {
    0U, {255U,255U,255U,255U,255U},
    {{255U,255U,255U},{255U,255U,255U}}
};
#endif
#endif
