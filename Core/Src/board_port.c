#include "main.h"
#include "board_io.h"
uint8_t board_read_buttons(void)
{
    uint8_t raw=0U;
    if(HAL_GPIO_ReadPin(BTN_1_GPIO_Port,BTN_1_Pin)==GPIO_PIN_SET) raw|=1U;
    if(HAL_GPIO_ReadPin(BTN_2_GPIO_Port,BTN_2_Pin)==GPIO_PIN_SET) raw|=2U;
    if(HAL_GPIO_ReadPin(BTN_3_GPIO_Port,BTN_3_Pin)==GPIO_PIN_SET) raw|=4U;
    if(HAL_GPIO_ReadPin(BTN_4_GPIO_Port,BTN_4_Pin)==GPIO_PIN_SET) raw|=8U;
    if(HAL_GPIO_ReadPin(BTN_USER_GPIO_Port,BTN_USER_Pin)==GPIO_PIN_SET) raw|=16U;
    return raw;
}
void board_write_lamp(uint8_t road,uint8_t bits)
{
    uint32_t a=road==0U?TL1_A_Pin:TL2_A_Pin;
    uint32_t b=road==0U?TL1_B_Pin:TL2_B_Pin;
    uint32_t set=((bits&1U)?a:0U)|((bits&2U)?b:0U);
    /* Both signals are on GPIOB: one BSRR store avoids software intermediate
     * encodings. Electrical propagation/skew still requires a board test. */
    GPIOB->BSRR=set|(((a|b)&~set)<<16U);
}
void board_blink(void)
{
    HAL_GPIO_TogglePin(LED_PA5_GPIO_Port,LED_PA5_Pin);
}
void board_blink_slow(void)
{
    HAL_GPIO_TogglePin(LED_PC9_GPIO_Port,LED_PC9_Pin);
}
