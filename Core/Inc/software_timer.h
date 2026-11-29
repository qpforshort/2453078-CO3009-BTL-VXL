#ifndef CO3009_SOFTWARE_TIMER_H
#define CO3009_SOFTWARE_TIMER_H
#include <stdint.h>

#define SOFTWARE_TIMER_COUNT 4U
/* Main/task context only. Flags latch until setTimer/stopTimer/Init.
 * duration_ms rounds UP to ticks; 0 expires immediately. Return 0 on
 * success, 1 for an invalid index. Time is measured on the 10 ms tick grid.
 */
extern uint8_t timer_flag[SOFTWARE_TIMER_COUNT];
void software_timer_init(void);
uint8_t setTimer(uint8_t index, uint32_t duration_ms);
uint8_t stopTimer(uint8_t index);
void timerRun(void); /* Register as a scheduler task with period 1 tick. */
#endif
