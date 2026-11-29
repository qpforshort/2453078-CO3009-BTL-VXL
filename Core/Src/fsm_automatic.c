#include "fsm_automatic.h"
#include "policy.h"
#include "software_timer.h"

static void start_phase(Phase phase)
{
    app_output_phase(phase);
    (void)setTimer(P3_POLICY.phase_timer, app_phase_ms(phase));
}
void fsm_automatic_enter(void)
{
    start_phase(P3_POLICY.auto_entry);
}
void fsm_automatic_run(Action action)
{
    if (action == ACT_MODE) {
        app_change_mode(P3_POLICY.next_mode[MODE_AUTO]);
    } else if (timer_flag[P3_POLICY.phase_timer] != 0U) {
        /* No catch-up loop: preserve a full visible phase when main is late. */
        start_phase((Phase)(((unsigned)g_app.phase + 1U) % PHASE_COUNT));
    }
}
