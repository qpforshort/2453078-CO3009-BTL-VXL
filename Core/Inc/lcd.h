#ifndef CO3009_LCD_H
#define CO3009_LCD_H
#include <stdint.h>
#include "global.h"

enum { LCD_DISABLED, LCD_PCF8574, LCD_GROVE_TEXT, LCD_GROVE_RGB_V4, LCD_GROVE_RGB_V5 };
enum { LCD_OFF, LCD_STARTING, LCD_READY, LCD_IO_ERROR };
enum { LCD_COLUMNS = 16, LCD_CELLS = 32 };

typedef struct {
    uint8_t profile, address, backlight_active_high;
    /* PCF8574 only: bit indices for RS, E, D4..D7 and backlight. R/W stays low. */
    uint8_t rs, enable, data[4], backlight;
} LcdConfig;

extern volatile uint8_t lcd_status, lcd_bus_error;
uint8_t lcd_config_valid(const LcdConfig *config);
void lcd_init(const LcdConfig *config, uint32_t now);
uint8_t lcd_busy(void);
void lcd_service(uint32_t now);
void lcd_render(const AppState *app, int32_t temp, uint32_t hum,
                uint8_t valid, uint8_t has_sample, uint8_t diagnostic);
#endif
