#include "fsm_tuning.h"
#include "policy.h"

void fsm_tuning_enter(void)
{
    g_app.draft = g_app.active;
    g_app.selected = P3_POLICY.tuning_entry;
    g_app.notice = NOTICE_EDIT;
    app_output_phase(PH_ALL_RED);
}
void fsm_tuning_run(Action action)
{
    uint32_t *value = &g_app.draft.ms[g_app.selected];
    ConfigResult result;
    switch (action) {
    case ACT_MODE:
        g_app.draft = g_app.active;
        app_change_mode(P3_POLICY.next_mode[MODE_TUNING]);
        g_app.notice = NOTICE_CANCELLED;
        break;
    case ACT_SELECT:
        g_app.selected = (LightColor)(((unsigned)g_app.selected + 1U) % COLOR_COUNT);
        g_app.notice = NOTICE_EDIT;
        break;
    case ACT_INC:
        if (*value > P3_POLICY.max_ms - P3_POLICY.step_ms) {
            g_app.notice = NOTICE_RANGE;
        } else { *value += P3_POLICY.step_ms; g_app.notice = NOTICE_EDIT; }
        break;
    case ACT_DEC:
        if (*value < P3_POLICY.min_ms + P3_POLICY.step_ms) {
            g_app.notice = NOTICE_RANGE;
        } else { *value -= P3_POLICY.step_ms; g_app.notice = NOTICE_EDIT; }
        break;
    case ACT_CONFIRM:
        result = app_validate(&g_app.draft);
        if (result == CONFIG_OK) {
            g_app.active = g_app.draft; /* The only live configuration commit. */
            app_change_mode(P3_POLICY.next_mode[MODE_TUNING]);
            g_app.notice = NOTICE_SAVED;
        } else {
            g_app.notice = result == CONFIG_RANGE ? NOTICE_RANGE : NOTICE_BALANCE;
        }
        break;
    default: break;
    }
}
