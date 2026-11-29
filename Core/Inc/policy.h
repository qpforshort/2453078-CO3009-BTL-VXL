#ifndef CO3009_P3_POLICY_H
#define CO3009_P3_POLICY_H
#include "global.h"
#include <stddef.h>

/* PROPOSED GROUP POLICY, NOT confirmed course rules or GPIO encodings.
 * Keep all editable P3 choices here; replace after Project_Group.docx arrives.
 * Events are debounced logical PRESS edges, with no hold auto-repeat in P3.
 * Simultaneous: first applicable action by priority; consume/drop the rest.
 * Mode events take precedence over an Auto timeout. Manual has no timeout.
 * Tuning MODE cancels; CONFIRM commits only a valid draft and returns to Auto.
 * Auto lateness: one transition, then a FULL next phase, never replay phases.
 */
typedef struct {
    LightColor road1, road2, duration_color;
} PhaseRule;
typedef struct {
    TimingConfig defaults;
    uint32_t min_ms, max_ms, step_ms, command_gap_ms;
    AppMode startup, next_mode[MODE_COUNT];
    Phase auto_entry, manual_entry;
    LightColor tuning_entry;
    uint8_t phase_timer;
    Button priority[BUTTON_COUNT];
    Action buttons[MODE_COUNT][BUTTON_COUNT];
    PhaseRule phases[PHASE_COUNT];
} AppPolicy;

static const AppPolicy P3_POLICY = {
    {{7000U, 5000U, 2000U}}, /* Red = Green + Amber, symmetric two-road cycle. */
    1000U, 99000U, 1000U, 200U,
    MODE_AUTO, {MODE_MANUAL, MODE_TUNING, MODE_AUTO},
    PH_RED_GREEN, PH_ALL_RED, RED, 0U,
    {BTN_1, BTN_USER, BTN_2, BTN_3, BTN_4},
    {
        {ACT_MODE, ACT_NONE,   ACT_NONE, ACT_NONE, ACT_NONE},
        {ACT_MODE, ACT_NEXT,   ACT_NONE, ACT_NONE, ACT_NONE},
        {ACT_MODE, ACT_SELECT, ACT_INC,  ACT_DEC,  ACT_CONFIRM}
    },
    {
        {RED,   GREEN, GREEN},
        {RED,   AMBER, AMBER},
        {GREEN, RED,   GREEN},
        {AMBER, RED,   AMBER}
    }
};

/* Proposed validation rule lives here too, not scattered among the FSMs. */
static inline ConfigResult policy_validate(const TimingConfig *config)
{
    unsigned i;
    if (config == NULL || P3_POLICY.step_ms == 0U) return CONFIG_RANGE;
    for (i = 0U; i < COLOR_COUNT; ++i) {
        if (config->ms[i] < P3_POLICY.min_ms || config->ms[i] > P3_POLICY.max_ms ||
            config->ms[i] % P3_POLICY.step_ms != 0U) return CONFIG_RANGE;
    }
    return (uint64_t)config->ms[RED] ==
           (uint64_t)config->ms[GREEN] + config->ms[AMBER] ? CONFIG_OK : CONFIG_BALANCE;
}
#endif
