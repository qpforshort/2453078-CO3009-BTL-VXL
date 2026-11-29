#ifndef CO3009_SCHEDULER_H
#define CO3009_SCHEDULER_H

#include <stdint.h>

#define SCH_TICK_MS       10U
#define SCH_MAX_TASKS     16U
#define SCH_MAX_INTERVAL  UINT32_C(0x7fffffff)
#define SCH_NO_TASK_ID    0U
#define SCH_OK            0U
#define SCH_ERROR         1U

typedef enum {
    SCH_ERR_NONE, SCH_ERR_FULL, SCH_ERR_NULL_TASK, SCH_ERR_INTERVAL,
    SCH_ERR_ID_NOT_FOUND, SCH_ERR_ID_EXHAUSTED, SCH_ERR_OVERRUN,
    SCH_ERR_REENTRANT
} SCH_Error;

/* DELAY/PERIOD: ticks, not ms. Delay 0 is ready immediately; period 0
 * is one-shot. Only Update runs in ISR; all other APIs run in main/tasks.
 * Init requires the tick interrupt stopped and no callback in progress.
 * Dispatch executes at most ONE callback; call repeatedly from main.
 * IDs stay valid for periodic tasks until deletion (Init starts a new session).
 */
void SCH_Init(void);
uint32_t SCH_Add_Task(void (*pFunc)(void), uint32_t DELAY, uint32_t PERIOD);
uint8_t SCH_Delete_Task(uint32_t taskID);
void SCH_Update(void);
void SCH_Dispatch_Tasks(void);
uint32_t SCH_GetTicks(void);
uint8_t SCH_GetTaskCount(void);
SCH_Error SCH_GetLastError(void); /* Sticky until Init. */

#ifdef SCH_HOST_TEST
/* Test setup only; not present in a firmware build. */
void SCH_TestSetTicks(uint32_t ticks);
void SCH_TestSetLateTicks(uint32_t ticks);
#endif
#endif
