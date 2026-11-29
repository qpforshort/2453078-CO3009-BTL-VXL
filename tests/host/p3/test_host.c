#include "global.h"
#include "app_io.h"
#include "scheduler.h"
#include "scheduler_port.h"
#include "software_timer.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s (tick=%lu)\n", __func__, __LINE__, #x, \
            (unsigned long)sim_tick); exit(EXIT_FAILURE); } } while (0)
#define RUN(test) do { test(); ++passed; printf("PASS %s\n", #test); } while (0)
#define KEY(button) ((uint8_t)(1U << (button)))

static uint32_t sim_tick, irq_mask;
static uint8_t in_isr, edges;
static LightColor lights[2];
static AppState lcd;
static unsigned writes, amber_writes, passed;

uint32_t SCH_PortEnterCritical(void)
{
    uint32_t saved = irq_mask;
    irq_mask = 1U;
    return saved;
}
void SCH_PortExitCritical(uint32_t saved) { CHECK(irq_mask == 1U); irq_mask = saved; }
uint8_t buttons_take_press(void)
{
    uint8_t result = edges;
    CHECK(in_isr == 0U && irq_mask == 0U);
    edges = 0U;
    return result;
}
void traffic_set(uint8_t road, LightColor color)
{
    CHECK(in_isr == 0U && irq_mask == 0U);
    CHECK(road < 2U && (unsigned)color < COLOR_COUNT);
    lights[road] = color;
    ++writes;
    if (color == AMBER) ++amber_writes;
    /* Checked after EVERY command, including intermediate output states. */
    CHECK(!(lights[0] == GREEN && lights[1] == GREEN));
}
void lcd_show(const AppState *view)
{
    CHECK(in_isr == 0U && irq_mask == 0U);
    lcd = *view;
}
static void drain(unsigned calls)
{
    while (calls-- != 0U) SCH_Dispatch_Tasks();
}
static void tick_only(unsigned n)
{
    while (n-- != 0U) {
        ++sim_tick;
        in_isr = 1U; SCH_Update(); in_isr = 0U;
    }
}
static void advance(unsigned n)
{
    while (n-- != 0U) { tick_only(1U); drain(8U); }
}
static void boot_at(uint32_t start)
{
    irq_mask = in_isr = edges = 0U;
    sim_tick = start;
    lights[0] = lights[1] = RED;
    writes = amber_writes = 0U;
    SCH_Init(); SCH_TestSetTicks(start); software_timer_init();
    CHECK(app_init() == SCH_OK);
    CHECK(SCH_Add_Task(timerRun, 1U, 1U) != SCH_NO_TASK_ID);
    CHECK(SCH_Add_Task(app_run, 1U, 1U) != SCH_NO_TASK_ID);
}
static void reset(void) { boot_at(0U); }
static void press_mask(uint8_t mask) { edges |= mask; advance(1U); }
static void press(Button button) { press_mask(KEY(button)); }
static void spaced_press(Button button) { advance(20U); press(button); }
static void expect(AppMode mode, Phase phase, LightColor r1, LightColor r2)
{
    CHECK(g_app.mode == mode && g_app.phase == phase);
    CHECK(lcd.mode == mode && lcd.phase == phase);
    CHECK(lights[0] == r1 && lights[1] == r2);
    CHECK(SCH_GetTaskCount() == 2U);
}
static void defaults_unchanged(void)
{
    CHECK(g_app.active.ms[RED] == 7000U && g_app.active.ms[GREEN] == 5000U &&
          g_app.active.ms[AMBER] == 2000U);
}
static void enter_tuning(void)
{
    press(BTN_1); spaced_press(BTN_1);
    expect(MODE_TUNING, PH_ALL_RED, RED, RED);
}

static void auto_full_cycle(void)
{
    reset(); expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    advance(499U); expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    advance(1U); expect(MODE_AUTO, PH_RED_AMBER, RED, AMBER);
    printf("TRACE auto tick=%lu R/A\n", (unsigned long)sim_tick);
    advance(199U); expect(MODE_AUTO, PH_RED_AMBER, RED, AMBER);
    advance(1U); expect(MODE_AUTO, PH_GREEN_RED, GREEN, RED);
    printf("TRACE auto tick=%lu G/R\n", (unsigned long)sim_tick);
    advance(500U); expect(MODE_AUTO, PH_AMBER_RED, AMBER, RED);
    printf("TRACE auto tick=%lu A/R\n", (unsigned long)sim_tick);
    advance(200U); expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    printf("TRACE auto tick=%lu R/G; full cycle 14000 ms\n", (unsigned long)sim_tick);
}
static void manual_valid_pairs(void)
{
    reset(); press(BTN_1); expect(MODE_MANUAL, PH_ALL_RED, RED, RED);
    spaced_press(BTN_2); expect(MODE_MANUAL, PH_RED_GREEN, RED, GREEN);
    spaced_press(BTN_2); expect(MODE_MANUAL, PH_RED_AMBER, RED, AMBER);
    spaced_press(BTN_2); expect(MODE_MANUAL, PH_GREEN_RED, GREEN, RED);
    spaced_press(BTN_2); expect(MODE_MANUAL, PH_AMBER_RED, AMBER, RED);
    spaced_press(BTN_2); expect(MODE_MANUAL, PH_RED_GREEN, RED, GREEN);
    advance(1500U); expect(MODE_MANUAL, PH_RED_GREEN, RED, GREEN);
    CHECK(timer_flag[0] == 0U);
}
static void tuning_valid_and_invalid(void)
{
    reset(); enter_tuning();
    spaced_press(BTN_3); /* Draft red 8, active red still 7. */
    defaults_unchanged(); CHECK(lcd.draft.ms[RED] == 8000U);
    spaced_press(BTN_USER); /* 8 != 5 + 2. */
    expect(MODE_TUNING, PH_ALL_RED, RED, RED);
    CHECK(lcd.notice == NOTICE_BALANCE); defaults_unchanged();
    spaced_press(BTN_2); CHECK(lcd.selected == GREEN);
    spaced_press(BTN_3); CHECK(lcd.draft.ms[GREEN] == 6000U);
    spaced_press(BTN_USER);
    expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    CHECK(lcd.notice == NOTICE_SAVED && g_app.active.ms[RED] == 8000U &&
          g_app.active.ms[GREEN] == 6000U && g_app.active.ms[AMBER] == 2000U);
    advance(599U); expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    advance(1U); expect(MODE_AUTO, PH_RED_AMBER, RED, AMBER);
    printf("TRACE tuning: rejected R8/G5/A2; accepted R8/G6/A2; green held 600 ticks\n");
}
static void tuning_bounds_and_cancel(void)
{
    unsigned i;
    TimingConfig invalid = {{0U, 5000U, 2000U}};
    reset(); enter_tuning();
    for (i = 0U; i < 6U; ++i) spaced_press(BTN_4);
    CHECK(lcd.draft.ms[RED] == 1000U);
    spaced_press(BTN_4); CHECK(lcd.draft.ms[RED] == 1000U && lcd.notice == NOTICE_RANGE);
    spaced_press(BTN_USER); CHECK(g_app.mode == MODE_TUNING); defaults_unchanged();
    spaced_press(BTN_1); expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    defaults_unchanged(); CHECK(lcd.notice == NOTICE_CANCELLED);
    reset(); enter_tuning();
    for (i = 0U; i < 92U; ++i) spaced_press(BTN_3);
    CHECK(lcd.draft.ms[RED] == 99000U);
    spaced_press(BTN_3); CHECK(lcd.draft.ms[RED] == 99000U && lcd.notice == NOTICE_RANGE);
    CHECK(app_validate(&invalid) == CONFIG_RANGE);
    invalid.ms[RED] = 7500U; CHECK(app_validate(&invalid) == CONFIG_RANGE);
    invalid.ms[RED] = UINT32_MAX; CHECK(app_validate(&invalid) == CONFIG_RANGE);
    CHECK(app_validate(NULL) == CONFIG_RANGE); defaults_unchanged();
}
static void switch_during_amber_and_timeout(void)
{
    reset(); advance(500U); expect(MODE_AUTO, PH_RED_AMBER, RED, AMBER);
    press(BTN_1); expect(MODE_MANUAL, PH_ALL_RED, RED, RED); CHECK(timer_flag[0] == 0U);
    advance(250U); expect(MODE_MANUAL, PH_ALL_RED, RED, RED);
    press(BTN_1); expect(MODE_TUNING, PH_ALL_RED, RED, RED);
    spaced_press(BTN_1); expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    advance(499U); expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    advance(1U); expect(MODE_AUTO, PH_RED_AMBER, RED, AMBER);
    reset(); advance(499U); press(BTN_1); /* Exact timeout: MODE wins. */
    expect(MODE_MANUAL, PH_ALL_RED, RED, RED); CHECK(amber_writes == 0U);
}
static void burst_and_simultaneous_events(void)
{
    unsigned i;
    reset(); press(BTN_1);
    for (i = 0U; i < 19U; ++i) { press(BTN_1); CHECK(g_app.mode == MODE_MANUAL); }
    press(BTN_1); CHECK(g_app.mode == MODE_TUNING); /* Exactly 200 ms apart. */
    advance(20U); press_mask((uint8_t)(KEY(BTN_1) | KEY(BTN_USER) | KEY(BTN_3)));
    expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    CHECK(lcd.notice == NOTICE_CANCELLED); defaults_unchanged();
    advance(1U); CHECK(g_app.mode == MODE_AUTO); /* No carry-over into new mode. */
    spaced_press(BTN_1); advance(1000U); CHECK(g_app.mode == MODE_MANUAL);
}
static void late_dispatch_holds_full_phase(void)
{
    unsigned before;
    reset(); before = writes; tick_only(600U);
    CHECK(writes == before); /* No output callback from ISR. */
    drain(1210U); expect(MODE_AUTO, PH_RED_AMBER, RED, AMBER);
    CHECK(amber_writes == 1U);
    advance(199U); expect(MODE_AUTO, PH_RED_AMBER, RED, AMBER);
    advance(1U); expect(MODE_AUTO, PH_GREEN_RED, GREEN, RED);
    printf("TRACE late: first dispatch at 600 -> R/A; next phase at 800 -> G/R\n");
}
static void output_command_safety(void)
{
    reset();
    CHECK(app_output_pair(GREEN, GREEN) == 0U);
    CHECK(lights[0] == RED && lights[1] == RED);
    CHECK(app_output_pair(GREEN, AMBER) == 0U);
    CHECK(app_output_pair(GREEN, RED) == 1U);
    CHECK(app_output_pair(RED, GREEN) == 1U);
    CHECK(app_output_pair(RED, RED) == 1U);
}
static void mixed_event_sequences(void)
{
    unsigned i;
    uint32_t random = UINT32_C(0x2453078);
    reset();
    for (i = 0U; i < 2000U; ++i) {
        random = random * UINT32_C(1664525) + UINT32_C(1013904223);
        advance((unsigned)(random % 40U));
        press_mask((uint8_t)((random >> 16) & 31U));
        CHECK(app_validate(&g_app.active) == CONFIG_OK);
        CHECK(SCH_GetTaskCount() == 2U);
        if (g_app.mode == MODE_TUNING) CHECK(lights[0] == RED && lights[1] == RED);
        else CHECK((lights[0] == RED && lights[1] == RED) ||
                   (lights[0] == RED && (lights[1] == GREEN || lights[1] == AMBER)) ||
                   (lights[1] == RED && (lights[0] == GREEN || lights[0] == AMBER)));
    }
    printf("TRACE mixed: 2000 event batches, %u individual light commands checked\n", writes);
}
static void tick_wrap_and_command_gap(void)
{
    unsigned i;
    boot_at(UINT32_MAX - 5U); press(BTN_1);
    for (i = 0U; i < 19U; ++i) { press(BTN_1); CHECK(g_app.mode == MODE_MANUAL); }
    press(BTN_1); CHECK(g_app.mode == MODE_TUNING);
    spaced_press(BTN_1); expect(MODE_AUTO, PH_RED_GREEN, RED, GREEN);
    advance(500U); expect(MODE_AUTO, PH_RED_AMBER, RED, AMBER);
}
int main(void)
{
    RUN(auto_full_cycle); RUN(manual_valid_pairs); RUN(tuning_valid_and_invalid);
    RUN(tuning_bounds_and_cancel); RUN(switch_during_amber_and_timeout);
    RUN(burst_and_simultaneous_events); RUN(late_dispatch_holds_full_phase);
    RUN(output_command_safety); RUN(mixed_event_sequences); RUN(tick_wrap_and_command_gap);
    printf("RESULT: %u/10 tests PASS; real P2 timers + P3 FSMs; tick=10 ms\n", passed);
    return EXIT_SUCCESS;
}
