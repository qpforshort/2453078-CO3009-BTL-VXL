#ifndef CO3009_SCHEDULER_PORT_H
#define CO3009_SCHEDULER_PORT_H

#include <stdint.h>

#if defined(SCH_HOST_TEST)
/* Single-threaded host harness models interrupt masking and pending IRQs. */
uint32_t SCH_PortEnterCritical(void);
void SCH_PortExitCritical(uint32_t saved);
#elif defined(STM32F103xB)
#include "stm32f1xx.h"
static inline uint32_t SCH_PortEnterCritical(void)
{
    uint32_t saved = __get_PRIMASK();
    __disable_irq();
    return saved;
}
static inline void SCH_PortExitCritical(uint32_t saved)
{
    __set_PRIMASK(saved); /* Restore, never unconditionally enable IRQs. */
}
#else
#error "Select SCH_HOST_TEST or the CubeIDE STM32F103xB target."
#endif
#endif
