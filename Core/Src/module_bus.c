#include "main.h"
#include "module_io.h"
#include "module_config.h"
/* STM32F1 RM0008 master sequences. Cooperative polling except for the bounded
 * final receive critical section required by ES096 below.
 * This port exclusively owns I2C1 after MX_I2C1_Init; NVIC I2C IRQs stay off.
 * No HAL blocking transfer or HAL *_IT BUSY wait enters the light task. */
static uint8_t active,stage,address7,count,index;
static uint8_t *buffer;
static BusOperation operation;
static BusResult terminal;
static uint32_t started;
static void reset_controller(void)
{
    uint32_t cr2=I2C1->CR2,ccr=I2C1->CCR,trise=I2C1->TRISE,oar=I2C1->OAR1;
    __HAL_RCC_I2C1_FORCE_RESET();__HAL_RCC_I2C1_RELEASE_RESET();
    I2C1->CR2=cr2;I2C1->CCR=ccr;I2C1->TRISE=trise;I2C1->OAR1=oar;
    I2C1->CR1=I2C_CR1_PE;
}
void module_bus_cancel(void) {reset_controller();active=0U;}
uint8_t module_bus_start(BusOperation op,uint8_t address,uint8_t *data,uint8_t length)
{
    if(active || address<8U || address>0x77U || op>BUS_RX ||
       (op!=BUS_PROBE && !data) || (op==BUS_TX && (length==0U || length>8U)) ||
       (op==BUS_RX && length!=1U && length!=3U && length!=7U))return 0U;
    operation=op;address7=address;buffer=data;count=length;index=stage=0U;
    started=HAL_GetTick();active=1U;terminal=BUS_PENDING;return 1U;
}
static BusResult finish(BusResult result)
{
    I2C1->CR1|=I2C_CR1_STOP;
    terminal=result;stage=5U;return BUS_PENDING;
}
BusResult module_bus_poll(void)
{
    uint32_t sr,mask;
    if(!active)return BUS_ERROR;
    if(HAL_GetTick()-started>=I2C_TRANSFER_TIMEOUT_MS){module_bus_cancel();return BUS_TIMEOUT;}
    if(stage==0U) {
        if((I2C1->SR2&I2C_SR2_BUSY) || (I2C1->CR1&I2C_CR1_STOP))return BUS_PENDING;
        I2C1->CR1=(I2C1->CR1&~I2C_CR1_POS)|I2C_CR1_ACK|I2C_CR1_START;
        stage=1U;return BUS_PENDING;
    }
    sr=I2C1->SR1;
    if(sr&I2C_SR1_ARLO){module_bus_cancel();return BUS_ERROR;}
    if(sr&(I2C_SR1_BERR|I2C_SR1_OVR)){module_bus_cancel();return BUS_ERROR;}
    if(sr&I2C_SR1_AF){I2C1->SR1&=~I2C_SR1_AF;return finish(BUS_NACK);}
    if(stage==5U) {
        if((I2C1->SR2&I2C_SR2_BUSY) || (I2C1->CR1&I2C_CR1_STOP))return BUS_PENDING;
        active=0U;return terminal;
    }
    if(stage==1U && (sr&I2C_SR1_SB)) {
        I2C1->DR=((uint32_t)address7<<1U)|(operation==BUS_RX?1U:0U);stage=2U;
    } else if(stage==2U && (sr&I2C_SR1_ADDR)) {
        mask=__get_PRIMASK();__disable_irq();
        if(operation==BUS_RX && count==1U)I2C1->CR1&=~I2C_CR1_ACK;
        (void)I2C1->SR1;(void)I2C1->SR2;
        if(operation==BUS_PROBE || (operation==BUS_RX && count==1U))I2C1->CR1|=I2C_CR1_STOP;
        __set_PRIMASK(mask);
        if(operation==BUS_PROBE){terminal=BUS_OK;stage=5U;}else stage=3U;
    } else if(stage==3U && operation==BUS_TX) {
        if(index<count && (sr&I2C_SR1_TXE))I2C1->DR=buffer[index++];
        else if(index==count && (sr&I2C_SR1_BTF))return finish(BUS_OK);
    } else if(stage==3U && operation==BUS_RX) {
        uint8_t left=(uint8_t)(count-index);
        if(left==1U && (sr&I2C_SR1_RXNE)) {
            buffer[index++]=(uint8_t)I2C1->DR;terminal=BUS_OK;stage=5U;
        } else if(left>3U && (sr&I2C_SR1_RXNE))buffer[index++]=(uint8_t)I2C1->DR;
        else if(left==3U && (sr&I2C_SR1_BTF)) {
            /* ES096 §2.8.2: mask from the N-2 read through STOP and N-1.
             * SysTick hardware keeps counting with IRQ masked. Bound the
             * stretch window to 1/4 of the configured 1 ms HAL tick. */
            const uint32_t span=SysTick->LOAD+1U;
            uint32_t spins=4096U;
            mask=__get_PRIMASK();__disable_irq();
            I2C1->CR1&=~I2C_CR1_ACK;
            const uint32_t start=SysTick->VAL;
            buffer[index++]=(uint8_t)I2C1->DR;
            while(!(I2C1->SR1&I2C_SR1_BTF)) {
                const uint32_t now=SysTick->VAL;
                const uint32_t elapsed=start>=now?start-now:start+span-now;
                if(elapsed>=span/4U || --spins==0U) {
                    __set_PRIMASK(mask);
                    module_bus_cancel();
                    return BUS_TIMEOUT;
                }
            }
            I2C1->CR1|=I2C_CR1_STOP;
            buffer[index++]=(uint8_t)I2C1->DR;
            __set_PRIMASK(mask);
            buffer[index++]=(uint8_t)I2C1->DR;
            terminal=BUS_OK;stage=5U;
        }
    }
    return BUS_PENDING;
}
