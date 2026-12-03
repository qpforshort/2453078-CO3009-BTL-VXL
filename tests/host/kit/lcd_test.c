#include "lcd.h"
#include "module_io.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t active, fails, address, count, *buffer;
static uint8_t payload[8], seen_pcf3, seen_rgb;
static uint8_t cursor;
static char screen[LCD_CELLS];
static unsigned calls, pcf_count, pcf_byte_count;
static uint8_t high_nibble, high_rs;
static const uint8_t init_nibbles[] = {3U, 3U, 3U, 2U};
static const uint8_t init_bytes[] = {0x28U, 0x08U, 0x01U, 0x06U, 0x0cU};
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
        assert(address == 0x21U);
        assert(count == 3U);
        assert(payload[0] == payload[2]);
        assert((payload[0] & 0x06U) == 0U); /* E and R/W low at rest. */
        assert(payload[1] == (uint8_t)(payload[0] | 4U));
        assert(payload[0] & 8U); /* Backlight. */
        seen_pcf3 = 1U;
        uint8_t n = (uint8_t)(payload[0] >> 4);
        uint8_t rs = (uint8_t)(payload[0] & 1U);
        if (pcf_count < 4U) {
            assert(!rs && n == init_nibbles[pcf_count]);
        } else if ((pcf_count & 1U) == 0U) {
            high_nibble = n; high_rs = rs;
        } else {
            uint8_t value = (uint8_t)((high_nibble << 4) | n);
            assert(rs == high_rs);
            if (pcf_byte_count < sizeof init_bytes)
                assert(!rs && value == init_bytes[pcf_byte_count]);
            ++pcf_byte_count;
            if (!rs && (value & 0x80U))
                cursor = (uint8_t)((value & 0x40U) ? 16U + (value & 15U) : value & 15U);
            if (rs && cursor < sizeof screen) screen[cursor++] = (char)value;
        }
        ++pcf_count;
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
    c.address = 0x21; c.enable = c.rs;
    assert(!lcd_config_valid(&c)); c.enable = 2U;
    assert(lcd_config_valid(&c));
    lcd_init(&c, 0); lcd_render(0, 0, 0, 0, 0, 1);
    run(0, 50);
    assert(lcd_status == LCD_READY && seen_pcf3 && pcf_byte_count >= sizeof init_bytes);
    assert(!memcmp(screen, "CO3009 DIAG     ", 16));
    assert(!memcmp(screen+16, "LCD CHECK       ", 16));
    puts("PASS reference 0x21 address, exact nibble/init sequence, E pulses and PCF text");

    /* Fail the low nibble after a successful high nibble. The cell must
     * not be marked as displayed; recovery must restart the full setup. */
    lcd_render(&app, 0, 0, 0, 0, 0);
    lcd_service(50); assert(active && lcd_busy());
    lcd_service(50); assert(active && lcd_busy());
    fails = 1U;
    lcd_service(50);
    assert(lcd_status == LCD_IO_ERROR && lcd_bus_error == BUS_NACK);
    assert(!active && !lcd_busy());
    pcf_count = pcf_byte_count = 0U;
    unsigned before_retry = calls;
    run(51, 90); assert(calls == before_retry);
    run(141, 70);
    assert(lcd_status == LCD_READY);
    assert(!memcmp(screen, "AUTO            ", 16));
    assert(!memcmp(screen+16, "Sensor waiting  ", 16));
    puts("PASS low-nibble NACK releases ownership, retries setup and redraws PCF text");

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
