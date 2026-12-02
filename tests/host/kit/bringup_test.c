#include "board_io.h"
#include "firmware_app.h"
#include "kit_config.h"
#include "module_io.h"
#include "scheduler.h"
#include <assert.h>
#include <stdio.h>

static uint8_t raw = 31U, lamps[2], active, last_address;
static unsigned fast_led, slow_led;
extern volatile uint32_t diag_one_shot_count;
volatile SensorView sensor_view;

uint32_t SCH_PortEnterCritical(void) { return 0U; }
void SCH_PortExitCritical(uint32_t saved) { (void)saved; }
uint8_t board_read_buttons(void) { return raw; }
void board_write_lamp(uint8_t road, uint8_t value)
{
    lamps[road] = value;
#if !FW_DIAGNOSTIC
    assert(!(lamps[0] == 1U && lamps[1] == 1U));
#endif
}
void board_blink(void) { ++fast_led; }
void board_blink_slow(void) { ++slow_led; }
void module_io_init(uint32_t now, uint8_t diag)
{ (void)now; (void)diag; active = last_address = 0U; }
void module_io_service(uint32_t now) { (void)now; assert(!active); }
uint8_t module_io_busy(void) { return 0U; }
uint8_t module_bus_start(BusOperation op, uint8_t addr, uint8_t *data, uint8_t len)
{
    assert(!active && op == BUS_TX && (addr == 0x21U || addr == 0x27U) && data && len);
    last_address = addr;
    active = 1U; return 1U;
}
BusResult module_bus_poll(void) { assert(active); active = 0U; return BUS_OK; }

static void advance(unsigned n)
{
    while (n--) {
        SCH_Update();
        for (unsigned j = 0; j < 8U; ++j) firmware_dispatch();
    }
}

#if !FW_DIAGNOSTIC
static void tap(uint8_t idle, Button button)
{
    raw = idle; advance(20);
    raw = (uint8_t)(idle ^ (1U << button)); advance(5);
    raw = idle; advance(20);
}

static void boot_and_save(uint8_t idle)
{
    raw = idle;
    assert(firmware_init() == SCH_OK);
    assert(board_ready && kit_apply == 0U && g_app.mode == MODE_AUTO);
    assert(lamps[0] == 3U && lamps[1] == 1U);
    advance(90);
    assert(!fast_led && !slow_led && !diag_one_shot_count);
    assert(lcd_status == LCD_READY && last_address == 0x21U);
    advance(430);
    assert(g_app.phase == PH_RED_AMBER && lamps[0] == 3U && lamps[1] == 2U);
    tap(idle, BTN_1);
    assert(g_app.mode == MODE_MANUAL && lamps[0] == 3U && lamps[1] == 3U);
    tap(idle, BTN_1);
    assert(g_app.mode == MODE_TUNING && g_app.selected == RED);
    tap(idle, BTN_3);
    assert(g_app.draft.ms[RED] == g_app.active.ms[RED] + 1000U);
    tap(idle, BTN_2);
    tap(idle, BTN_3);
    tap(idle, BTN_USER);
    assert(g_app.mode == MODE_AUTO && g_app.notice == NOTICE_SAVED);
    assert(g_app.active.ms[RED] == 8000U && g_app.active.ms[GREEN] == 6000U);
    assert(kit_apply == 0U && kit_result == KIT_IDLE);
}
#endif

int main(void)
{
#if FW_DIAGNOSTIC
    BoardConfig c = {1U, {0U,0U,0U,0U,0U}, {{0U,1U,2U},{0U,1U,2U}}};
    assert(firmware_init() == SCH_OK);
    advance(400);
    assert(!board_ready && lcd_status == LCD_OFF);
    assert(fast_led == 8U && slow_led == 4U && diag_one_shot_count == 1U);
    kit_board = c; kit_apply = KIT_APPLY_BOARD; advance(1);
    assert(!board_ready && kit_result == KIT_INVALID);
    puts("PASS Diagnostic cadence, one-shot and profile guard");
#else
    boot_and_save(0x1fU); /* USER active low. */
    boot_and_save(0x0fU); /* USER active high. */
    kit_lcd.address = 0x38U;
    kit_apply = KIT_APPLY_LCD; advance(10);
    assert(board_ready && kit_result == KIT_INVALID && last_address == 0x21U);
    kit_apply = KIT_APPLY_BOARD; advance(1);
    assert(board_ready && kit_result == KIT_INVALID);
    puts("PASS Application starts without debugger; both USER polarities save timing");
#endif
    kit_lcd.profile = LCD_PCF8574; kit_lcd.address = 0x27;
    kit_apply = KIT_APPLY_LCD; advance(90);
    assert(kit_result == KIT_APPLIED && lcd_status == LCD_READY);
    kit_lcd.profile = LCD_DISABLED; kit_apply = KIT_APPLY_LCD; advance(4);
    assert(kit_result == KIT_APPLIED && lcd_status == LCD_OFF);
    puts("PASS LCD configuration during runtime without reset");
}
