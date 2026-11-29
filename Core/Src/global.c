#include "global.h"
#include "policy.h"
#include "app_io.h"
#include "fsm_automatic.h"
#include "fsm_manual.h"
#include "fsm_tuning.h"
#include "scheduler.h"
#include "software_timer.h"

AppState g_app;
static uint32_t last_run_tick, last_command_tick;
static uint8_t ran_once, command_seen, initialized;

ConfigResult app_validate(const TimingConfig *config)
{
    return policy_validate(config);
}

uint8_t app_output_pair(LightColor road1, LightColor road2)
{
    unsigned i;
    uint8_t valid = (uint8_t)(road1 == RED && road2 == RED);
    for (i = 0U; i < PHASE_COUNT; ++i) {
        if (road1 == P3_POLICY.phases[i].road1 && road2 == P3_POLICY.phases[i].road2)
            valid = 1U;
    }
    /* Invariant guard stays even if the proposed phase table is edited. */
    if (road1 == GREEN && road2 == GREEN) valid = 0U;
    if (valid == 0U) road1 = road2 = RED;
    /* Break before make at the LOGICAL API boundary. No GPIO assumptions. */
    traffic_set(0U, RED);
    traffic_set(1U, RED);
    if (road1 != RED) traffic_set(0U, road1);
    if (road2 != RED) traffic_set(1U, road2);
    return valid;
}

void app_output_phase(Phase phase)
{
    g_app.phase = phase;
    if ((unsigned)phase < PHASE_COUNT) {
        (void)app_output_pair(P3_POLICY.phases[phase].road1, P3_POLICY.phases[phase].road2);
    } else (void)app_output_pair(RED, RED);
}

uint32_t app_phase_ms(Phase phase)
{
    return (unsigned)phase < PHASE_COUNT ?
        g_app.active.ms[P3_POLICY.phases[phase].duration_color] : 0U;
}

void app_change_mode(AppMode mode)
{
    (void)stopTimer(P3_POLICY.phase_timer); /* Clear old count AND timeout flag. */
    g_app.mode = mode;
    g_app.notice = NOTICE_NONE;
    switch (mode) {
    case MODE_AUTO:   fsm_automatic_enter(); break;
    case MODE_MANUAL: fsm_manual_enter(); break;
    case MODE_TUNING: fsm_tuning_enter(); break;
    default: app_output_phase(PH_ALL_RED); initialized = 0U; break;
    }
}

uint8_t app_init(void)
{
    initialized = ran_once = command_seen = 0U;
    last_run_tick = last_command_tick = SCH_GetTicks();
    g_app = (AppState){0};
    g_app.draft = P3_POLICY.defaults;
    if (P3_POLICY.phase_timer >= SOFTWARE_TIMER_COUNT ||
        P3_POLICY.step_ms > P3_POLICY.max_ms ||
        app_validate(&P3_POLICY.defaults) != CONFIG_OK) {
        g_app.mode = MODE_TUNING;
        g_app.notice = NOTICE_RANGE;
        app_output_phase(PH_ALL_RED);
        lcd_show(&g_app);
        return SCH_ERROR; /* Caller must not schedule app_run after failure. */
    }
    g_app.active = P3_POLICY.defaults;
    initialized = 1U;
    app_change_mode(P3_POLICY.startup);
    lcd_show(&g_app);
    return initialized != 0U ? SCH_OK : SCH_ERROR;
}

void app_run(void)
{
    uint8_t edges = buttons_take_press(); /* Consume once, including dropped edges. */
    uint32_t now = SCH_GetTicks();
    uint32_t gap_ticks = P3_POLICY.command_gap_ms / SCH_TICK_MS +
        (uint32_t)(P3_POLICY.command_gap_ms % SCH_TICK_MS != 0U);
    Action action = ACT_NONE;
    unsigned i;
    if (initialized == 0U || (ran_once != 0U && now == last_run_tick)) return;
    ran_once = 1U;
    last_run_tick = now;
    for (i = 0U; i < BUTTON_COUNT; ++i) {
        Button key = P3_POLICY.priority[i];
        if ((edges & (uint8_t)(1U << key)) != 0U &&
            P3_POLICY.buttons[g_app.mode][key] != ACT_NONE) {
            action = P3_POLICY.buttons[g_app.mode][key];
            break;
        }
    }
    if (action != ACT_NONE) {
        if (command_seen != 0U && now - last_command_tick < gap_ticks) action = ACT_NONE;
        else { last_command_tick = now; command_seen = 1U; }
    }
    switch (g_app.mode) {
    case MODE_AUTO: fsm_automatic_run(action); break;
    case MODE_MANUAL: fsm_manual_run(action); break;
    case MODE_TUNING: fsm_tuning_run(action); break;
    default: break;
    }
    lcd_show(&g_app);
}
