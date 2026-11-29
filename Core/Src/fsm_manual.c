#include "fsm_manual.h"
#include "policy.h"

void fsm_manual_enter(void)
{
    app_output_phase(P3_POLICY.manual_entry);
}
void fsm_manual_run(Action action)
{
    if (action == ACT_MODE) {
        app_change_mode(P3_POLICY.next_mode[MODE_MANUAL]);
    } else if (action == ACT_NEXT) {
        Phase next = g_app.phase == PH_ALL_RED ? P3_POLICY.auto_entry :
            (Phase)(((unsigned)g_app.phase + 1U) % PHASE_COUNT);
        app_output_phase(next);
    }
}
