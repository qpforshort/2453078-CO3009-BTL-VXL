#include "software_timer.h"
#include "scheduler.h"

uint8_t timer_flag[SOFTWARE_TIMER_COUNT];
static uint32_t remaining[SOFTWARE_TIMER_COUNT];
static uint32_t last_tick;

void software_timer_init(void)
{
    uint8_t i;
    for (i = 0U; i < SOFTWARE_TIMER_COUNT; ++i) {
        remaining[i] = 0U;
        timer_flag[i] = 0U;
    }
    last_tick = SCH_GetTicks();
}

void timerRun(void)
{
    uint8_t i;
    uint32_t now = SCH_GetTicks();
    uint32_t elapsed = now - last_tick; /* Unsigned modulo tick wrap. */
    last_tick = now;
    for (i = 0U; i < SOFTWARE_TIMER_COUNT; ++i) {
        if (remaining[i] != 0U) {
            if (elapsed >= remaining[i]) {
                remaining[i] = 0U;
                timer_flag[i] = 1U;
            } else remaining[i] -= elapsed;
        }
    }
}

uint8_t setTimer(uint8_t index, uint32_t duration_ms)
{
    if (index >= SOFTWARE_TIMER_COUNT) return SCH_ERROR;
    /* Consume old elapsed ticks BEFORE arming: delayed timerRun callbacks
     * must not charge their old backlog against a newly started timer. */
    timerRun();
    remaining[index] = duration_ms / SCH_TICK_MS +
                       (uint32_t)(duration_ms % SCH_TICK_MS != 0U);
    timer_flag[index] = (uint8_t)(duration_ms == 0U);
    return SCH_OK;
}

uint8_t stopTimer(uint8_t index)
{
    if (index >= SOFTWARE_TIMER_COUNT) return SCH_ERROR;
    remaining[index] = 0U;
    timer_flag[index] = 0U;
    return SCH_OK;
}
