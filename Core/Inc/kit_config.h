#ifndef CO3009_KIT_CONFIG_H
#define CO3009_KIT_CONFIG_H
#include "board_io.h"
#include "lcd.h"

enum { KIT_APPLY_BOARD = 1, KIT_APPLY_LCD = 2 };
enum { KIT_IDLE, KIT_APPLIED, KIT_INVALID, KIT_APP_ERROR };

/* Editable debugger mailboxes. Write the fields first and kit_apply last.
 * Application accepts the board profile once; reset before changing a live map.
 * The confirmed compile-time defaults determine whether the app starts on reset. */
extern volatile BoardConfig kit_board;
extern volatile LcdConfig kit_lcd;
extern volatile uint8_t kit_apply, kit_result;

/* Course-kit PCF8574 profile: supplied peer report section 3.3.4 and
 * reference repo board_config.h (TV3_LCD_ADDRESS=0x21).
 * Address is 7-bit. P1/RW stays low in the driver. */
static const LcdConfig KIT_LCD_DEFAULT = {
#if defined(FW_DIAGNOSTIC) && FW_DIAGNOSTIC == 0
    LCD_PCF8574, 0x21U, 1U, 0U, 2U, {4U, 5U, 6U, 7U}, 3U
#else
    LCD_DISABLED, 0U, 1U, 0U, 2U, {4U, 5U, 6U, 7U}, 3U
#endif
};
#endif
