#include "lcd.h"
#include "module_io.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t active, fails, address, count, *buffer;
static uint8_t payload[8], seen_pcf3, seen_pcf6, seen_rgb;
static uint8_t cursor;
static char screen[LCD_CELLS];
static unsigned calls;
uint8_t module_bus_start(BusOperation op, uint8_t a, uint8_t *data, uint8_t n)
{
    assert(!active && op == BUS_TX && n <= sizeof payload);
    active = 1U; ++calls; address = a; buffer = data; count = n;
    memcpy(payload, data, n);
    return 1U;
}
BusResult module_bus_poll(void)
{
    assert(active && !memcmp(payload, buffer, count));
    active = 0U;
    if (fails) { --fails; return BUS_NACK; }
    if (address == 0x3eU) {
        assert(count == 2U);
        if (payload[0] == 0x80U && (payload[1] & 0x80U))
            cursor = (uint8_t)((payload[1] & 0x40U) ? 16U + (payload[1] & 15U) : payload[1] & 15U);
        if (payload[0] == 0x40U && cursor < sizeof screen) screen[cursor++] = (char)payload[1];
    } else if (address == 0x30U || address == 0x62U) {
        assert(count == 2U); seen_rgb = 1U;
    } else {
        assert(address == 0x27U);
        assert(count == 3U || count == 6U);
        for (unsigned i = 0; i < count; i += 3) {
            assert(payload[i] == payload[i + 2]);
            assert((payload[i] & 0x06U) == 0U);
            assert(payload[i + 1] == (uint8_t)(payload[i] | 4U));
        }
        if (count == 3U) seen_pcf3 = 1U;
        else seen_pcf6 = 1U;
    }
    return BUS_OK;
}
static void run(uint32_t now, uint32_t ticks)
{
    for (uint32_t i = 0; i < ticks; ++i)
        for (unsigned j = 0; j < 16; ++j) lcd_service(now + i);
}
int main(void)
{
    LcdConfig c = {LCD_DISABLED, 0U, 1U, 0U, 2U, {4U, 5U, 6U, 7U}, 3U};
    AppState app = {0};
    assert(lcd_config_valid(&c));
    lcd_init(&c, 0); run(0, 30);
    assert(!calls && lcd_status == LCD_OFF);
    c.profile = LCD_PCF8574; c.address = 0x38;
    assert(!lcd_config_valid(&c));
    c.address = 0x27; c.enable = c.rs;
    assert(!lcd_config_valid(&c)); c.enable = 2U;
    assert(lcd_config_valid(&c));
    lcd_init(&c, 0); lcd_render(0, 0, 0, 0, 0, 1);
    run(0, 50);
    assert(lcd_status == LCD_READY && seen_pcf3 && seen_pcf6);
    puts("PASS LCD disabled guard, PCF validation, 4-bit init and E pulses");

    c.profile = LCD_GROVE_RGB_V5; c.address = 0x3e;
    lcd_init(&c, 100); lcd_render(&app, -1234, 5678, 1, 1, 0);
    run(100, 50);
    assert(lcd_status == LCD_READY && seen_rgb);
    assert(!memcmp(screen+16, "T-12.3C H056.7% ", 16));
    unsigned old = calls;
    run(150, 50); assert(calls == old);
    app.mode = MODE_TUNING; app.selected = AMBER;
    app.draft.ms[AMBER] = 3000U; app.notice = NOTICE_BALANCE;
    lcd_render(&app, 0, 0, 0, 0, 0); run(200, 20);
    assert(!memcmp(screen, "Amber  003s     ", 16));
    assert(!memcmp(screen+16, "Red=Green+Amber ", 16));
    puts("PASS Grove initialization/backlight, measurements and tuning text, no idle redraw");

    app.mode = MODE_AUTO;
    lcd_render(&app, 0, 0, 0, 1, 0); run(220, 20);
    assert(!memcmp(screen+16, "Sensor stale    ", 16));
    c.profile = LCD_GROVE_TEXT;
    lcd_init(&c, 300); fails = 1U;
    lcd_render(0, 0, 0, 0, 0, 1); run(300, 10);
    assert(lcd_status == LCD_IO_ERROR && !lcd_busy());
    old = calls; run(310, 80); assert(calls == old);
    run(390, 60);
    assert(lcd_status == LCD_READY && !memcmp(screen+16, "LCD CHECK       ", 16));
    puts("PASS stale sample indication, NACK backoff and display recovery");
}
