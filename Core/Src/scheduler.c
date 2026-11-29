#include "scheduler.h"
#include "scheduler_port.h"
#include <stddef.h>

typedef struct {
    void (*pTask)(void);
    uint32_t Delay;  /* Head: remaining ticks. Others: gap from predecessor. */
    uint32_t Period;
    uint8_t RunMe;   /* Only the head's flag is used. */
    uint32_t TaskID;
} sTask;

static volatile sTask queue[SCH_MAX_TASKS];
static volatile uint8_t count;
static volatile uint32_t ticks, late_ticks;
static volatile uint8_t timing_fault;
static volatile SCH_Error last_error;
static uint32_t next_id;
static uint8_t dispatching;

/* Helpers run with interrupts masked. When the head is overdue, the queue
 * origin is its planned release, NOT now; late_ticks measures that debt.
 * A positive head Delay implies late_ticks == 0.
 */
static void settle_head(void)
{
    uint32_t consumed;
    if (count == 0U) {
        late_ticks = 0U;
        return;
    }
    consumed = queue[0].Delay < late_ticks ? queue[0].Delay : late_ticks;
    queue[0].Delay -= consumed;
    late_ticks -= consumed;
    queue[0].RunMe = (uint8_t)(queue[0].Delay == 0U);
}

/* Insert relative to the SAME origin as the existing delta queue.
 * Equal releases use registration ID order, including periodic reinsertions.
 */
static void insert_task(sTask task, uint32_t delay)
{
    uint8_t pos = 0U, i;
    while (pos < count) {
        if (delay < queue[pos].Delay ||
            (delay == queue[pos].Delay && task.TaskID < queue[pos].TaskID)) {
            break;
        }
        delay -= queue[pos].Delay;
        ++pos;
    }
    for (i = count; i > pos; --i) queue[i] = queue[i - 1U];
    task.Delay = delay;
    task.RunMe = 0U;
    queue[pos] = task;
    if (pos < count) queue[pos + 1U].Delay -= delay;
    ++count;
}

static void remove_at(uint8_t pos)
{
    uint8_t i;
    /* Removing a node must transfer its gap, not advance later deadlines. */
    if (pos + 1U < count) queue[pos + 1U].Delay += queue[pos].Delay;
    for (i = pos; i + 1U < count; ++i) queue[i] = queue[i + 1U];
    --count;
    /* Do not clear late_ticks here: Dispatch may reinsert a periodic task
     * against the removed head's origin before settling elapsed time. */
}

void SCH_Init(void)
{
    uint32_t saved;
    if (dispatching != 0U) {
        last_error = SCH_ERR_REENTRANT;
        return;
    }
    saved = SCH_PortEnterCritical();
    count = 0U;
    ticks = late_ticks = 0U;
    next_id = 1U;
    timing_fault = 0U;
    last_error = SCH_ERR_NONE;
    SCH_PortExitCritical(saved);
}

void SCH_Update(void)
{
    /* O(1): one clock, one head, one debt counter; no loop or callback. */
    ++ticks;
    if (timing_fault != 0U || count == 0U) return;
    if (queue[0].Delay > 0U) {
        --queue[0].Delay;
    } else if (late_ticks < SCH_MAX_INTERVAL) {
        ++late_ticks;
    } else {
        timing_fault = 1U;
        last_error = SCH_ERR_OVERRUN;
        return; /* Explicit fault, never silently wrap the elapsed debt. */
    }
    queue[0].RunMe = (uint8_t)(queue[0].Delay == 0U);
}

uint32_t SCH_Add_Task(void (*pFunc)(void), uint32_t DELAY, uint32_t PERIOD)
{
    sTask task;
    uint32_t saved = SCH_PortEnterCritical();
    uint32_t id = SCH_NO_TASK_ID;
    if (timing_fault != 0U) last_error = SCH_ERR_OVERRUN;
    else if (pFunc == NULL) last_error = SCH_ERR_NULL_TASK;
    else if (DELAY > SCH_MAX_INTERVAL || PERIOD > SCH_MAX_INTERVAL)
        last_error = SCH_ERR_INTERVAL;
    else if (count == SCH_MAX_TASKS) last_error = SCH_ERR_FULL;
    else if (next_id == 0U) last_error = SCH_ERR_ID_EXHAUSTED;
    else {
        id = next_id++;
        task = (sTask){pFunc, 0U, PERIOD, 0U, id};
        /* External Add is relative to NOW, not the overdue queue origin.
         * Both terms <= 2^31-1, so this sum fits uint32_t. */
        insert_task(task, late_ticks + DELAY);
        settle_head();
    }
    SCH_PortExitCritical(saved);
    return id;
}

uint8_t SCH_Delete_Task(uint32_t taskID)
{
    uint8_t pos, result = SCH_ERROR;
    uint32_t saved = SCH_PortEnterCritical();
    if (timing_fault != 0U) last_error = SCH_ERR_OVERRUN;
    else {
        for (pos = 0U; pos < count; ++pos) {
            if (queue[pos].TaskID == taskID) {
                remove_at(pos);
                settle_head();
                result = SCH_OK;
                break;
            }
        }
        if (result != SCH_OK) last_error = SCH_ERR_ID_NOT_FOUND;
    }
    SCH_PortExitCritical(saved);
    return result;
}

void SCH_Dispatch_Tasks(void)
{
    void (*callback)(void) = NULL;
    uint32_t saved;
    if (dispatching != 0U) {
        last_error = SCH_ERR_REENTRANT;
        return;
    }
    dispatching = 1U;
    saved = SCH_PortEnterCritical();
    if (timing_fault == 0U && count != 0U && queue[0].RunMe != 0U) {
        sTask task = queue[0];
        callback = task.pTask;
        remove_at(0U);
        /* Period is relative to the OLD planned release. Reinsert BEFORE
         * settling debt: missed releases catch up in order without drift.
         * Restore the queue before calling user code, allowing self-delete. */
        if (task.Period != 0U) insert_task(task, task.Period);
        settle_head();
    }
    SCH_PortExitCritical(saved);
    if (callback != NULL) callback(); /* No IRQ lock around user code. */
    dispatching = 0U;
}

uint32_t SCH_GetTicks(void)
{
    uint32_t saved = SCH_PortEnterCritical();
    uint32_t value = ticks;
    SCH_PortExitCritical(saved);
    return value;
}

uint8_t SCH_GetTaskCount(void)
{
    uint32_t saved = SCH_PortEnterCritical();
    uint8_t value = count;
    SCH_PortExitCritical(saved);
    return value;
}

SCH_Error SCH_GetLastError(void)
{
    uint32_t saved = SCH_PortEnterCritical();
    SCH_Error value = last_error;
    SCH_PortExitCritical(saved);
    return value;
}

#ifdef SCH_HOST_TEST
void SCH_TestSetTicks(uint32_t value) { ticks = value; }
void SCH_TestSetLateTicks(uint32_t value) { late_ticks = value; }
#endif
