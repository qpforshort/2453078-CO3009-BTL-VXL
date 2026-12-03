#include "main.h"
#include "module_io.h"
#include <assert.h>
#include <stdio.h>
I2C_HandleTypeDef hi2c1;
static HAL_StatusTypeDef result;
static uint32_t error;
static unsigned calls;
static uint16_t expected_address, expected_count;
static BusOperation expected_operation;
static uint8_t *expected_buffer;
static HAL_StatusTypeDef check(I2C_HandleTypeDef *h, uint16_t a, uint8_t *b,
                              uint16_t n, uint32_t timeout, BusOperation op)
{
    assert(h == &hi2c1 && a == expected_address && timeout == 2U);
    assert(op == expected_operation && b == expected_buffer && n == expected_count);
    ++calls; h->ErrorCode = error; return result;
}
HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *h, uint16_t a,
                                        uint8_t *b, uint16_t n, uint32_t t)
{ return check(h,a,b,n,t,BUS_TX); }
HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *h, uint16_t a,
                                       uint8_t *b, uint16_t n, uint32_t t)
{ return check(h,a,b,n,t,BUS_RX); }
HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *h, uint16_t a,
                                       uint32_t trials, uint32_t t)
{ assert(trials == 1U); return check(h,a,0,0,t,BUS_PROBE); }
uint32_t HAL_I2C_GetError(I2C_HandleTypeDef *h) { return h->ErrorCode; }
static void transfer(BusOperation op, uint8_t address, uint8_t *b, uint8_t n,
                     HAL_StatusTypeDef status, uint32_t err, BusResult expected)
{
    expected_operation=op; expected_address=(uint16_t)(address<<1U);
    expected_buffer=b; expected_count=n; result=status; error=err;
    unsigned before=calls;
    assert(module_bus_start(op,address,b,n));
    assert(!module_bus_start(op,address,b,n));
    assert(calls==before); /* Queuing never touches HAL. */
    assert(module_bus_poll()==expected && calls==before+1U);
    assert(module_bus_poll()==BUS_ERROR && calls==before+1U);
}
int main(void)
{
    uint8_t b[7]={0};
    module_bus_cancel();
    transfer(BUS_TX,0x21,b,3,HAL_OK,0,BUS_OK);
    transfer(BUS_RX,0x38,b,7,HAL_OK,0,BUS_OK);
    transfer(BUS_PROBE,0x21,0,0,HAL_OK,0,BUS_OK);
    transfer(BUS_TX,0x21,b,3,HAL_ERROR,HAL_I2C_ERROR_AF,BUS_NACK);
    transfer(BUS_PROBE,0x27,0,0,HAL_ERROR,0,BUS_NACK);
    transfer(BUS_RX,0x38,b,1,HAL_TIMEOUT,0,BUS_TIMEOUT);
    transfer(BUS_TX,0x21,b,3,HAL_ERROR,HAL_I2C_ERROR_TIMEOUT,BUS_TIMEOUT);
    transfer(BUS_TX,0x21,b,3,HAL_ERROR,HAL_I2C_ERROR_BERR,BUS_ERROR);
    transfer(BUS_TX,0x21,b,3,HAL_BUSY,0,BUS_ERROR);
    assert(!module_bus_start(BUS_TX,0x21,0,3));
    assert(!module_bus_start(BUS_RX,0x38,b,2));
    assert(!module_bus_start((BusOperation)-1,0x21,b,3));
    assert(module_bus_start(BUS_TX,0x21,b,3)); module_bus_cancel();
    assert(module_bus_poll()==BUS_ERROR);
    puts("PASS HAL adapter: addresses shifted once, TX/RX/probe, 2 ms argument, error mapping and cancel");
}
