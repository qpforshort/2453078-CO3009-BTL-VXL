#include "firmware_app.h"
#include "module_io.h"
#include "kit_config.h"
#include "scheduler.h"
#include "software_timer.h"

#ifndef FW_DIAGNOSTIC
#error "Choose Diagnostic or Application build configuration."
#endif

volatile BoardConfig kit_board;
volatile LcdConfig kit_lcd;
volatile uint8_t kit_apply, kit_result;
volatile uint32_t diag_one_shot_count;

#if FW_DIAGNOSTIC
static void diag_one_shot(void) { ++diag_one_shot_count; }
#endif

static void apply_kit_profile(uint32_t now)
{
    uint8_t request = kit_apply;
    if (!request || ((request & KIT_APPLY_LCD) && lcd_busy())) return;
    BoardConfig board = kit_board;
    LcdConfig display = kit_lcd;
    uint8_t board_rejected = 0U;
    kit_apply = 0U;
    if (request & KIT_APPLY_BOARD) {
#if FW_DIAGNOSTIC
        board_rejected = 1U;
#else
        board_rejected = board_ready || !board_config_valid(&board);
#endif
    }
    if ((request & ~(KIT_APPLY_BOARD | KIT_APPLY_LCD)) ||
        board_rejected ||
        ((request & KIT_APPLY_LCD) && !lcd_config_valid(&display))) {
        kit_result = KIT_INVALID;
        return;
    }
    if (request & KIT_APPLY_BOARD) {
        board_io_init(&board);
        if (app_init() != SCH_OK) {
            board_ready = 0U;
            kit_result = KIT_APP_ERROR;
            return;
        }
    }
    if (request & KIT_APPLY_LCD) lcd_init(&display, now);
    kit_result = KIT_APPLIED;
}

static void service(void)
{
    static uint32_t last_display;
    uint32_t now = SCH_GetTicks();
    apply_kit_profile(now);
    board_poll(now);
    timerRun();
#if FW_DIAGNOSTIC
    board_diagnostic();
#else
    if (board_ready) app_run();
#endif
    if ((uint32_t)(now - last_display) >= 10U) {
        const AppState view = board_lcd_view;
        lcd_render(board_ready ? &view : 0, sensor_view.temperature_centi,
                   sensor_view.humidity_centi, sensor_view.valid, sensor_view.has_sample,
                   FW_DIAGNOSTIC);
        last_display = now;
    }
}

uint8_t firmware_init(void)
{
    SCH_Init();
    software_timer_init();
    kit_board = BOARD_CONFIG;
    kit_lcd = KIT_LCD_DEFAULT;
    kit_apply = kit_result = 0U;
    diag_one_shot_count = 0U;
    board_io_init(&BOARD_CONFIG);
    module_io_init(SCH_GetTicks(), FW_DIAGNOSTIC);
    lcd_init(&KIT_LCD_DEFAULT, SCH_GetTicks());
#if !FW_DIAGNOSTIC
    if (board_ready && app_init() != SCH_OK) return SCH_ERROR;
#endif
    if (SCH_Add_Task(service, 1U, 1U) == SCH_NO_TASK_ID) return SCH_ERROR;
#if FW_DIAGNOSTIC
    if (SCH_Add_Task(board_blink, 50U, 50U) == SCH_NO_TASK_ID ||
        SCH_Add_Task(board_blink_slow, 100U, 100U) == SCH_NO_TASK_ID ||
        SCH_Add_Task(diag_one_shot, 300U, 0U) == SCH_NO_TASK_ID) return SCH_ERROR;
#endif
    return SCH_OK;
}

void firmware_dispatch(void)
{
    SCH_Dispatch_Tasks();
    /* One owner of the receive buffer while this shared I2C port is active.
     * Prioritize scan/DHT between LCD writes; no bus delay in timer IRQ. */
    if (!lcd_busy()) module_io_service(SCH_GetTicks());
    if (!module_io_busy()) lcd_service(SCH_GetTicks());
}
