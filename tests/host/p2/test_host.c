#include "scheduler.h"
#include "scheduler_port.h"
#include "software_timer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #x); \
    exit(EXIT_FAILURE); } } while (0)
#define RUN(test) do { test(); ++passed; printf("PASS %s\n", #test); } while (0)

typedef struct { char tag; uint32_t at; } Event;
static Event events[256];
static unsigned event_count, passed;
static uint32_t now, irq_mask, self_id;
static unsigned in_isr, pending_tick;
static void tick(unsigned n);

uint32_t SCH_PortEnterCritical(void)
{
    uint32_t saved = irq_mask;
    irq_mask = 1U;
    return saved;
}
void SCH_PortExitCritical(uint32_t saved)
{
    CHECK(irq_mask == 1U);
    irq_mask = saved;
    if (irq_mask == 0U && pending_tick != 0U) {
        pending_tick = 0U;
        tick(1U); /* Simulate an IRQ delivered immediately after unlock. */
    }
}
static void tick(unsigned n)
{
    CHECK(irq_mask == 0U);
    while (n-- != 0U) {
        ++now;
        in_isr = 1U;
        SCH_Update();
        in_isr = 0U;
    }
}
static void pump(void)
{
    unsigned i;
    for (i = 0U; i < 128U; ++i) SCH_Dispatch_Tasks();
}
static void advance(unsigned n)
{
    while (n-- != 0U) { tick(1U); pump(); }
}
static void reset(void)
{
    irq_mask = in_isr = pending_tick = 0U;
    event_count = 0U;
    now = 0U;
    SCH_Init();
    software_timer_init();
}
static void record(char tag)
{
    CHECK(in_isr == 0U && irq_mask == 0U);
    CHECK(event_count < sizeof events / sizeof events[0]);
    events[event_count++] = (Event){tag, now};
}
static void a(void) { record('A'); }
static void b(void) { record('B'); }
static void c(void) { record('C'); }
static void d(void) { record('D'); }
static uint32_t add(void (*fn)(void), uint32_t delay, uint32_t period)
{
    uint32_t id = SCH_Add_Task(fn, delay, period);
    CHECK(id != SCH_NO_TASK_ID);
    return id;
}
static void event(unsigned index, char tag, uint32_t at)
{
    CHECK(index < event_count);
    CHECK(events[index].tag == tag && events[index].at == at);
}

static void periodic(void)
{
    reset(); add(a, 2U, 3U); advance(11U);
    CHECK(event_count == 4U);
    event(0U, 'A', 2U); event(1U, 'A', 5U);
    event(2U, 'A', 8U); event(3U, 'A', 11U);
}
static void one_shot(void)
{
    uint32_t id;
    reset(); id = add(a, 3U, 0U); advance(20U);
    CHECK(event_count == 1U && SCH_GetTaskCount() == 0U);
    event(0U, 'A', 3U);
    CHECK(SCH_Delete_Task(id) == SCH_ERROR);
    add(b, 0U, 0U); pump(); event(1U, 'B', 20U);
}
static void same_deadline(void)
{
    reset(); add(a, 3U, 0U); add(b, 3U, 0U); advance(3U);
    CHECK(event_count == 2U); event(0U, 'A', 3U); event(1U, 'B', 3U);
    reset(); add(a, 1U, 2U); add(b, 3U, 0U); advance(3U);
    CHECK(event_count == 3U); event(1U, 'A', 3U); event(2U, 'B', 3U);
}
static void deletion(unsigned target)
{
    uint32_t ids[4];
    unsigned i, out = 0U;
    reset();
    /* Deliberately register out of time order; target refers to sorted time. */
    ids[3] = add(d, 8U, 0U); ids[1] = add(b, 4U, 0U);
    ids[0] = add(a, 2U, 0U); ids[2] = add(c, 6U, 0U);
    tick(1U); CHECK(SCH_Delete_Task(ids[target]) == SCH_OK); advance(7U);
    CHECK(event_count == 3U);
    for (i = 0U; i < 4U; ++i)
        if (i != target) event(out++, (char)('A' + i), (i + 1U) * 2U);
}
static void delete_head(void) { deletion(0U); }
static void delete_middle(void) { deletion(1U); }
static void delete_tail(void) { deletion(3U); }

static void late_dispatch(void)
{
    const char *order = "ABAAA";
    unsigned i;
    reset(); add(a, 2U, 3U); add(b, 4U, 0U); add(c, 13U, 0U);
    tick(11U); CHECK(event_count == 0U); /* ISR never calls a callback. */
    pump(); CHECK(event_count == 5U);
    for (i = 0U; i < 5U; ++i) event(i, order[i], 11U);
    advance(1U); CHECK(event_count == 5U);
    advance(1U); event(5U, 'C', 13U); /* Unrelated future task not shifted. */
    advance(1U); event(6U, 'A', 14U); /* Original periodic phase preserved. */
    printf("TRACE late: planned A@2 B@4 A@5 A@8 A@11 -> actual @11; C@13 A@14\n");
}
static void mutations_while_late(void)
{
    uint32_t id;
    reset(); id = add(a, 2U, 0U); add(b, 4U, 0U); add(c, 10U, 0U);
    tick(6U); CHECK(SCH_Delete_Task(id) == SCH_OK); pump();
    CHECK(event_count == 1U); event(0U, 'B', 6U);
    advance(4U); event(1U, 'C', 10U);
    reset(); add(a, 2U, 0U); add(c, 10U, 0U);
    tick(6U); add(b, 2U, 0U); pump(); event(0U, 'A', 6U);
    advance(2U); event(1U, 'B', 8U); advance(2U); event(2U, 'C', 10U);
}
static void self_remove(void)
{
    record('A'); CHECK(SCH_Delete_Task(self_id) == SCH_OK); add(b, 1U, 0U);
}
static void slow_callback(void) { record('A'); tick(2U); }
static void recursive_callback(void) { record('A'); SCH_Dispatch_Tasks(); }
static void callbacks_and_irq_boundary(void)
{
    reset(); self_id = add(self_remove, 1U, 1U); advance(5U);
    CHECK(event_count == 2U); event(0U, 'A', 1U); event(1U, 'B', 2U);
    reset(); add(slow_callback, 1U, 0U); add(b, 2U, 0U); add(c, 4U, 0U);
    advance(1U); event(1U, 'B', 3U); advance(1U); event(2U, 'C', 4U);
    reset(); pending_tick = 1U; add(a, 1U, 0U);
    CHECK(now == 1U && event_count == 0U); pump(); event(0U, 'A', 1U);
    irq_mask = 1U; add(b, 1U, 0U); (void)SCH_GetTicks();
    CHECK(irq_mask == 1U); irq_mask = 0U; advance(1U); event(1U, 'B', 2U);
    reset(); add(recursive_callback, 0U, 0U); pump();
    CHECK(event_count == 1U && SCH_GetLastError() == SCH_ERR_REENTRANT);
}
static void bounds_and_full_queue(void)
{
    unsigned i;
    uint32_t id;
    reset(); CHECK(SCH_Add_Task(NULL, 0U, 0U) == SCH_NO_TASK_ID);
    CHECK(SCH_GetLastError() == SCH_ERR_NULL_TASK);
    CHECK(SCH_Add_Task(a, UINT32_MAX, 0U) == SCH_NO_TASK_ID);
    CHECK(SCH_Add_Task(a, 0U, UINT32_MAX) == SCH_NO_TASK_ID);
    CHECK(SCH_GetLastError() == SCH_ERR_INTERVAL);
    reset(); id = add(a, SCH_MAX_INTERVAL, 0U);
    CHECK(SCH_Delete_Task(id) == SCH_OK);
    for (i = 0U; i < SCH_MAX_TASKS; ++i) add(a, 1U, 1U);
    CHECK(SCH_Add_Task(b, 0U, 0U) == SCH_NO_TASK_ID);
    advance(2U); CHECK(event_count == SCH_MAX_TASKS * 2U);
    CHECK(SCH_GetTaskCount() == SCH_MAX_TASKS);
    reset(); add(a, 0U, 0U); SCH_TestSetLateTicks(SCH_MAX_INTERVAL);
    tick(1U); pump(); CHECK(event_count == 0U);
    CHECK(SCH_GetLastError() == SCH_ERR_OVERRUN);
    CHECK(SCH_Add_Task(b, 1U, 0U) == SCH_NO_TASK_ID);
}
static void timer_rounding_flags_and_stop(void)
{
    reset(); add(timerRun, 1U, 1U);
    CHECK(setTimer(0U, 15U) == SCH_OK); setTimer(1U, 30U);
    advance(1U); CHECK(timer_flag[0] == 0U && timer_flag[1] == 0U);
    advance(1U); CHECK(timer_flag[0] == 1U && timer_flag[1] == 0U);
    advance(1U); CHECK(timer_flag[1] == 1U);
    setTimer(0U, 10U); CHECK(timer_flag[0] == 0U);
    stopTimer(0U); advance(3U); CHECK(timer_flag[0] == 0U && timer_flag[1] == 1U);
    setTimer(2U, 0U); CHECK(timer_flag[2] == 1U);
    CHECK(setTimer(SOFTWARE_TIMER_COUNT, 10U) == SCH_ERROR);
    CHECK(stopTimer(SOFTWARE_TIMER_COUNT) == SCH_ERROR);
    setTimer(3U, UINT32_MAX); advance(2U); CHECK(timer_flag[3] == 0U);
}
static void timer_lateness_and_rearm(void)
{
    reset(); add(timerRun, 1U, 1U); setTimer(0U, 30U); setTimer(1U, 80U);
    tick(5U); CHECK(timer_flag[0] == 0U); pump();
    CHECK(timer_flag[0] == 1U && timer_flag[1] == 0U);
    advance(3U); CHECK(timer_flag[1] == 1U);
    reset(); add(timerRun, 1U, 1U); tick(5U);
    setTimer(0U, 30U); pump(); CHECK(timer_flag[0] == 0U);
    advance(2U); CHECK(timer_flag[0] == 0U);
    advance(1U); CHECK(timer_flag[0] == 1U);
}
static void tick_wrap(void)
{
    reset(); now = UINT32_MAX - 1U; SCH_TestSetTicks(now); software_timer_init();
    add(timerRun, 1U, 1U); add(a, 3U, 0U); setTimer(0U, 30U);
    advance(2U); CHECK(SCH_GetTicks() == 0U && timer_flag[0] == 0U);
    advance(1U); CHECK(timer_flag[0] == 1U); event(0U, 'A', 1U);
}

int main(void)
{
    RUN(periodic); RUN(one_shot); RUN(same_deadline);
    RUN(delete_head); RUN(delete_middle); RUN(delete_tail);
    RUN(late_dispatch); RUN(mutations_while_late);
    RUN(callbacks_and_irq_boundary); RUN(bounds_and_full_queue);
    RUN(timer_rounding_flags_and_stop); RUN(timer_lateness_and_rearm); RUN(tick_wrap);
    printf("RESULT: %u/%u tests PASS; tick=%u ms; real scheduler.c + software_timer.c\n",
           passed, passed, SCH_TICK_MS);
    return EXIT_SUCCESS;
}
