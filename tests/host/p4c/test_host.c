#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "module_io.h"
#include "module_config.h"
#include "scheduler.h"
static uint8_t *rx, length, addr;
static BusOperation op;
static unsigned starts, cancels, light_runs;
static BusResult reply;
static uint8_t frame[7]={0x18U,0x80U,0U,0x06U,0U,0U,0U};
static uint8_t status=0x18U;
uint32_t SCH_PortEnterCritical(void){return 0U;}
void SCH_PortExitCritical(uint32_t saved){(void)saved;}
uint8_t module_bus_start(BusOperation operation,uint8_t address,uint8_t *data,uint8_t size)
{op=operation;addr=address;rx=data;length=size;++starts;return 1U;}
void module_bus_cancel(void){++cancels;}
BusResult module_bus_poll(void)
{
    if(reply==BUS_OK && op==BUS_RX) {
        if(length==1U)rx[0]=status;else memcpy(rx,frame,7U);
    }
    return reply;
}
static void step(uint32_t t){module_io_service(t);}
static void prepare(uint32_t base)
{
    starts=0U;reply=BUS_OK;status=0x18U;module_io_init(base,0U);
    step(base+10U);assert(starts==0U);
    step(base+11U);assert(op==BUS_TX && length==1U && rx[0]==0x71U);
    step(base+11U);step(base+11U);assert(op==BUS_RX && length==1U);
    step(base+11U);step(base+12U);assert(starts==2U);
    step(base+13U);assert(op==BUS_TX && length==3U && rx[0]==0xacU && rx[1]==0x33U && rx[2]==0U);
    step(base+13U);step(base+22U);assert(starts==3U);
    step(base+23U);assert(op==BUS_RX && length==7U && addr==DHT20_ADDRESS7);
}
static void light_task(void){++light_runs;}
int main(void)
{
    /* Known synthetic vector: 50% RH, 25 C; independent CRC vector 0x23. */
    frame[6]=0x23U;
    prepare(0U);step(23U);
    assert(sensor_view.valid && sensor_view.humidity_centi==5000U && sensor_view.temperature_centi==2500);
    puts("PASS protocol order, minimum waits, CRC and fixed-point conversion");
    frame[6]^=1U;prepare(0U);step(23U);
    assert(sensor_view.error==DHT_CRC_ERROR && !sensor_view.valid);
    puts("PASS corrupt frame is rejected without publishing a sample");
    frame[0]=0x98U;prepare(0U);step(23U);step(38U);
    assert(sensor_view.error==DHT_BUSY_TIMEOUT);
    puts("PASS sensor busy deadline");
    frame[0]=0x18U;frame[6]=0x23U;prepare(UINT32_MAX-15U);step(7U);
    assert(sensor_view.valid);step(507U);assert(!sensor_view.valid && sensor_view.has_sample);
    puts("PASS tick wrap and stale sample validity");
    module_io_init(0U,0U);reply=BUS_NACK;step(11U);step(11U);
    assert(sensor_view.error==DHT_BUS_NACK);
    reply=BUS_OK;status=0U;module_io_init(0U,0U);
    step(11U);step(11U);step(11U);step(11U);
    assert(sensor_view.error==DHT_CAL_REQUIRED);
    puts("PASS absent sensor and calibration-required error");
    module_io_init(0U,1U);reply=BUS_OK;
    for(unsigned n=8U;n<=0x77U;++n){step(0U);assert(addr==n && op==BUS_PROBE);step(0U);}
    assert(i2c_scan_done && i2c_scan_result[0]==0U && i2c_scan_result[0x38]==BUS_OK);
    i2c_scan_request=1U;reply=BUS_NACK;step(1U);step(1U);
    assert(i2c_scan_result[8]==BUS_NACK && !i2c_scan_done);
    puts("PASS scan range, result table and restart");
    module_io_init(0U,0U);reply=BUS_PENDING;SCH_Init();
    assert(SCH_Add_Task(light_task,1U,1U)!=SCH_NO_TASK_ID);
    for(unsigned t=1U;t<=20U;++t){SCH_Update();SCH_Dispatch_Tasks();step(t);}
    assert(light_runs==20U && sensor_view.error==DHT_BUS_TIMEOUT && cancels>0U);
    puts("PASS stuck bus timeout while scheduled light task continues");
    puts("RESULT: 7/7 P4C host groups PASS; no physical sensor values");
    return 0;
}

