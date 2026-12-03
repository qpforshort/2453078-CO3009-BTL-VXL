#include "lcd.h"
#include "module_io.h"
#include "module_config.h"
#include <string.h>

typedef struct { uint8_t reg, value; } RegisterValue;
static const uint8_t seq_pcf[] = {0x03,0x03,0x03,0x02,0x28,0x08,0x01,0x06,0x0c};
static const uint8_t seq_grove[] = {0x28,0x28,0x28,0x28,0x0c,0x01,0x06};
static const RegisterValue rgb4[] = {{0x00,0x00},{0x08,0xff},{0x01,0x20},{0x04,0xff},{0x03,0xff},{0x02,0xff}};
static const RegisterValue rgb5[] = {{0x00,0x07},{0x04,0x15},{0x06,0xff},{0x07,0xff},{0x08,0xff}};
volatile uint8_t lcd_status, lcd_bus_error;
static LcdConfig cfg;
static char desired[LCD_CELLS], shown[LCD_CELLS];
static uint8_t tx[6], initializing, step, waiting, cell_index, sent;
static uint8_t second_half;
static uint32_t stamp;
enum { LCD_TX_INIT = 1, LCD_TX_CURSOR, LCD_TX_DATA };
static uint8_t cursor;

uint8_t lcd_config_valid(const LcdConfig *c)
{
    if (c->profile == LCD_DISABLED) return 1U;
    if (c->profile > LCD_GROVE_RGB_V5 || c->address == DHT20_ADDRESS7) return 0U;
    if (c->profile != LCD_PCF8574) return c->address == 0x3eU;
    /* PCF8574 / PCF8574A documented 7-bit address ranges. */
    if (!((c->address >= 0x20U && c->address <= 0x27U) ||
          (c->address >= 0x38U && c->address <= 0x3fU))) return 0U;
    if (c->backlight_active_high > 1U) return 0U;
    const uint8_t pins[] = {c->rs,c->enable,c->data[0],c->data[1],c->data[2],c->data[3],c->backlight};
    uint8_t used = 0U;
    for (unsigned i = 0U; i < sizeof pins; ++i) {
        if (pins[i] > 7U || (used & (1U << pins[i]))) return 0U;
        used |= (uint8_t)(1U << pins[i]);
    }
    return 1U;
}

void lcd_init(const LcdConfig *c, uint32_t now)
{
    /* Caller changes the profile only while this client owns no transaction. */
    cfg = *c;
    memset(shown, 0, sizeof shown);
    memset(desired, ' ', sizeof desired);
    cursor = LCD_CELLS;
    initializing = 1U;
    step = waiting = 0U;
    second_half = 0U;
    stamp = now;
    lcd_bus_error = BUS_OK;
    lcd_status = cfg.profile == LCD_DISABLED ? LCD_OFF : LCD_STARTING;
}

uint8_t lcd_busy(void) { return waiting != 0U; }

static void nibble(uint8_t *out, uint8_t x, uint8_t data)
{
    uint8_t b = (uint8_t)((data ? (1U << cfg.rs) : 0U) |
                         (cfg.backlight_active_high ? (1U << cfg.backlight) : 0U));
    for (unsigned k = 0U; k < 4U; ++k)
        if (x & (1U << k)) b |= (uint8_t)(1U << cfg.data[k]);
    out[0] = b;
    out[1] = (uint8_t)(b | (1U << cfg.enable));
    out[2] = b;
}

static uint8_t send_lcd(uint8_t value, uint8_t data, uint8_t raw_nibble)
{
    if (cfg.profile == LCD_PCF8574) {
        nibble(tx, raw_nibble ? value : (uint8_t)(value >> 4), data);
        if (!raw_nibble) nibble(tx + 3, value & 15U, data);
        /* Match the reference: one 3-byte E-low/high/low transfer per
         * nibble, high nibble first. Retain ownership until both finish. */
        if (!module_bus_start(BUS_TX, cfg.address, tx, 3U)) return 0U;
        second_half = raw_nibble ? 0U : 1U;
        return 1U;
    }
    tx[0] = data ? 0x40U : 0x80U;
    tx[1] = value;
    return module_bus_start(BUS_TX, cfg.address, tx, 2U);
}

static uint8_t init_length(void)
{
    if (cfg.profile == LCD_PCF8574) return (uint8_t)sizeof seq_pcf;
    return (uint8_t)(sizeof seq_grove +
        (cfg.profile == LCD_GROVE_RGB_V4 ? sizeof rgb4 / sizeof *rgb4 :
         cfg.profile == LCD_GROVE_RGB_V5 ? sizeof rgb5 / sizeof *rgb5 : 0U));
}

void lcd_service(uint32_t now)
{
    if (lcd_status == LCD_OFF) return;
    if (waiting) {
        uint8_t job = waiting;
        BusResult result = module_bus_poll();
        if (result == BUS_PENDING) return;
        if (result == BUS_OK && second_half) {
            second_half = 0U;
            if (module_bus_start(BUS_TX, cfg.address, tx + 3, 3U)) return;
            result = BUS_ERROR;
        }
        second_half = 0U;
        waiting = 0U;
        if (result != BUS_OK) {
            lcd_status = LCD_IO_ERROR;
            lcd_bus_error = (uint8_t)result;
            initializing = 1U;
            step = 0U;
            cursor = LCD_CELLS;
            memset(shown, 0, sizeof shown);
            stamp = now;
            return;
        }
        if (job == LCD_TX_INIT) {
            ++step; stamp = now;
            if (step == init_length()) {
                initializing = 0U;
                lcd_status = LCD_READY;
                lcd_bus_error = BUS_OK;
            }
        } else if (job == LCD_TX_CURSOR) {
            cursor = cell_index;
        } else {
            shown[cell_index] = (char)sent;
            cursor = (uint8_t)(cell_index + 1U);
            if (cursor == LCD_COLUMNS) cursor = LCD_CELLS; /* Other DDRAM line. */
        }
        return;
    }
    if (initializing) {
        uint32_t delay = lcd_status == LCD_IO_ERROR ? 100U : step == 0U ? 6U : 2U;
        if ((uint32_t)(now - stamp) < delay) return;
        if (cfg.profile == LCD_PCF8574) {
            if (send_lcd(seq_pcf[step], 0U, step < 4U)) waiting = LCD_TX_INIT;
        } else if (step < sizeof seq_grove) {
            if (send_lcd(seq_grove[step], 0U, 0U)) waiting = LCD_TX_INIT;
        } else {
            const uint8_t newer = (uint8_t)(cfg.profile == LCD_GROVE_RGB_V5);
            const RegisterValue *item = (newer ? rgb5 : rgb4) + (step - sizeof seq_grove);
            tx[0] = item->reg; tx[1] = item->value;
            if (module_bus_start(BUS_TX, newer ? 0x30U : 0x62U, tx, 2U)) waiting = LCD_TX_INIT;
        }
        if (waiting && lcd_status == LCD_IO_ERROR) lcd_status = LCD_STARTING;
        return;
    }
    for (cell_index = 0U; cell_index < LCD_CELLS && desired[cell_index] == shown[cell_index]; ++cell_index) { }
    if (cell_index == LCD_CELLS) return;
    if (cursor != cell_index) {
        if (send_lcd((uint8_t)(cell_index < LCD_COLUMNS ? 0x80U + cell_index :
                              0xc0U + cell_index - LCD_COLUMNS), 0U, 0U))
            waiting = LCD_TX_CURSOR;
    } else {
        sent = (uint8_t)desired[cell_index];
        if (send_lcd(sent, 1U, 0U)) waiting = LCD_TX_DATA;
    }
}

/* The display is ASCII; no floating point or printf dependency. */
static void put(unsigned pos, const char *s)
{
    unsigned end = (pos / LCD_COLUMNS + 1U) * LCD_COLUMNS;
    while (pos < end && *s) desired[pos++] = *s++;
}

static void digits(unsigned pos, unsigned count, uint32_t value)
{
    while (count) { desired[pos + --count] = (char)('0' + value % 10U); value /= 10U; }
}

void lcd_render(const AppState *app, int32_t temp, uint32_t hum,
                uint8_t valid, uint8_t has_sample, uint8_t diagnostic)
{
    static const char *const notice[] = {"", "Adjust value", "Invalid range",
                                          "Red=Green+Amber", "Timing saved", "Cancelled"};
    static const char *const color[] = {"Red", "Green", "Amber"};
    memset(desired, ' ', sizeof desired);
    if (diagnostic) {
        put(0U, "CO3009 DIAG"); put(16U, "LCD CHECK");
    } else if (app && app->mode == MODE_TUNING && (unsigned)app->selected < COLOR_COUNT) {
        const uint32_t ms = app->draft.ms[app->selected];
        put(0U, color[app->selected]); digits(7U, 3U, ms / 1000U);
        put(10U, "s");
        if ((unsigned)app->notice < sizeof notice / sizeof *notice)
            put(16U, notice[app->notice]);
    } else {
        put(0U, !app ? "MAP PENDING" : app->mode == MODE_MANUAL ? "MANUAL" : "AUTO");
        if (!valid) {
            put(16U, has_sample ? "Sensor stale" : "Sensor waiting");
        } else {
            uint32_t mag = (uint32_t)(temp < 0 ? -(int64_t)temp : temp);
            put(16U, "T+00.0C H000.0%");
            desired[17] = temp < 0 ? '-' : '+';
            digits(18U, 2U, mag / 100U);
            digits(21U, 1U, mag / 10U % 10U);
            digits(25U, 3U, hum / 100U);
            digits(29U, 1U, hum / 10U % 10U);
        }
    }
}
