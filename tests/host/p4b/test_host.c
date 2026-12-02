#include <assert.h>
#include <stdio.h>
#include "board_io.h"
#include "app_io.h"
#include "scheduler.h"
#include "software_timer.h"
static uint8_t raw, outputs[2];
static unsigned writes;
/* Synthetic fixture only; these are NOT measured kit encodings. */
static const BoardConfig fixture={1U,{0U,0U,0U,0U,0U},{{0U,1U,2U},{0U,1U,2U}}};
uint32_t SCH_PortEnterCritical(void) {return 0U;}
void SCH_PortExitCritical(uint32_t value) {(void)value;}
uint8_t board_read_buttons(void) {return raw;}
void board_write_lamp(uint8_t road,uint8_t bits)
{
    outputs[road]=bits; ++writes;
    assert(!(outputs[0]==1U && outputs[1]==1U));
}
void board_blink(void) {}
static void sample(uint32_t start,uint32_t end)
{ uint32_t t; for(t=start;t<=end;++t) board_poll(t); }
static void integrated_service(void)
{ board_poll(SCH_GetTicks()); timerRun(); app_run(); }
int main(void)
{
    BoardConfig invalid=fixture;
    board_io_init(&BOARD_CONFIG); writes=0U;
    traffic_set(0U,GREEN); assert(!board_ready && writes==0U);
    invalid.lamps[0][GREEN]=invalid.lamps[0][RED];
    board_io_init(&invalid); assert(!board_ready);
    puts("PASS unknown/duplicate map blocks application outputs");
    raw=30U; board_io_init(&fixture); sample(0U,5U);
    assert(buttons_take_press()==0U); /* Held at boot does not trigger. */
    raw=31U; sample(6U,9U); raw=30U; board_poll(10U);
    raw=31U; board_poll(11U); raw=30U; sample(12U,15U);
    assert(buttons_take_press()==1U); assert(buttons_take_press()==0U);
    sample(16U,30U); assert(buttons_take_press()==0U);
    puts("PASS bounce, startup hold, one edge per press, consume once");
    raw=31U; sample(31U,34U); raw=30U; board_poll(35U);
    sample(100U,102U); assert(buttons_take_press()==0U);
    board_poll(103U); assert(buttons_take_press()==1U);
    puts("PASS dispatcher gap restarts debounce interval");
    raw=31U; board_io_init(&fixture);
    board_poll(UINT32_MAX-3U); board_poll(UINT32_MAX-2U);
    board_poll(UINT32_MAX-1U); board_poll(UINT32_MAX);
    raw=28U; sample(0U,3U); assert(buttons_take_press()==3U);
    puts("PASS tick wrap and simultaneous buttons");
    raw=31U; board_io_init(&fixture); sample(0U,5U);
    raw=30U; sample(6U,88U);
    assert(board_take_long_press()==0U);
    board_poll(89U); assert(board_take_long_press()==1U);
    sample(90U,180U); assert(board_take_long_press()==0U);
    raw=31U; sample(181U,184U);
    raw=30U; sample(185U,188U); sample(240U,330U);
    assert(board_take_long_press()==0U);
    raw=31U; sample(331U,334U);
    raw=30U; sample(335U,338U);
    board_io_init(&fixture); /* A held key must not survive reinitialization. */
    sample(1000U,1100U);
    assert(buttons_take_press()==0U && board_take_long_press()==0U);
    puts("PASS long press once per hold, no inference across a sampling gap");
    traffic_set(0U,GREEN); traffic_set(1U,GREEN);
    assert(outputs[0]==1U && outputs[1]==0U);
    traffic_set(0U,RED); traffic_set(1U,GREEN);
    assert(outputs[1]==1U);
    puts("PASS green interlock for every emitted command");
    raw=31U; board_io_init(&fixture); SCH_Init(); software_timer_init();
    assert(app_init()==SCH_OK);
    assert(SCH_Add_Task(integrated_service,1U,1U)!=SCH_NO_TASK_ID);
    for(unsigned t=0U;t<1500U;++t) {SCH_Update(); SCH_Dispatch_Tasks();}
    assert(g_app.mode==MODE_AUTO);
    raw=30U;
    for(unsigned t=0U;t<4U;++t) {SCH_Update(); SCH_Dispatch_Tasks();}
    assert(g_app.mode==MODE_MANUAL);
    puts("PASS real scheduler/timers/FSM with debounced GPIO fixture");
    puts("RESULT: 7/7 P4B adapter groups PASS (synthetic electrical fixture)");
    return 0;
}
