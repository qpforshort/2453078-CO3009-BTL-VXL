#include "firmware_app.h"
#include "module_io.h"
#include "board_io.h"
#include "scheduler.h"
#include "software_timer.h"
#ifndef FW_DIAGNOSTIC
#error "Choose Diagnostic or Application build configuration."
#endif
static void service(void)
{
    board_poll(SCH_GetTicks());
    timerRun();
#if FW_DIAGNOSTIC
    board_diagnostic();
#else
    if(board_ready) app_run();
#endif
}
uint8_t firmware_init(void)
{
    SCH_Init();
    software_timer_init();
    board_io_init(&BOARD_CONFIG);
    module_io_init(SCH_GetTicks(), FW_DIAGNOSTIC);
#if !FW_DIAGNOSTIC
    if(board_ready && app_init()!=SCH_OK) return SCH_ERROR;
#endif
    if(SCH_Add_Task(service,1U,1U)==SCH_NO_TASK_ID) return SCH_ERROR;
#if FW_DIAGNOSTIC
    if(SCH_Add_Task(board_blink,50U,50U)==SCH_NO_TASK_ID) return SCH_ERROR;
#endif
    return SCH_OK;
}
void firmware_dispatch(void)
{
    SCH_Dispatch_Tasks();
    module_io_service(SCH_GetTicks()); /* One bounded I2C step, main only. */
}
