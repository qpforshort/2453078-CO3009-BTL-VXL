#include "module_io.h"
#include "module_config.h"
volatile SensorView sensor_view;
volatile uint8_t i2c_scan_result[128],i2c_scan_address,i2c_scan_done,i2c_scan_request;
volatile uint8_t lcd_unavailable;
static uint8_t diag,state,waiting,buf[7];
static uint32_t stamp,transfer_stamp,conversion_stamp;
enum {BOOT,STATUS_CMD,STATUS_READ,SETTLE,TRIGGER,CONVERT,READ_FRAME,REST};
static void fail(DhtError error,uint32_t now)
{ sensor_view.error=error; sensor_view.valid=0U; ++sensor_view.failures; state=REST; stamp=now; }
static uint8_t crc8(const uint8_t *data)
{
    uint8_t crc=0xffU; unsigned i,b;
    for(i=0;i<6U;++i) {crc^=data[i]; for(b=0;b<8U;++b)
        crc=(uint8_t)((crc&0x80U)?((unsigned)crc<<1U)^0x31U:(unsigned)crc<<1U);}
    return crc;
}
void module_io_init(uint32_t now,uint8_t diagnostic)
{
    unsigned i; module_bus_cancel(); diag=diagnostic; state=BOOT; waiting=0U; stamp=now;
    sensor_view=(SensorView){0}; sensor_view.error=DHT_STARTING;
    for(i=0;i<128U;++i)i2c_scan_result[i]=0U;
    i2c_scan_address=8U; i2c_scan_done=0U; i2c_scan_request=0U;
    lcd_unavailable=1U; /* API/RAM view retained; no unidentified LCD traffic. */
}
static void begin(BusOperation op,uint8_t address,uint8_t length,uint32_t now)
{
    transfer_stamp=now;
    waiting=1U;
    if(!module_bus_start(op,address,buf,length)) waiting=2U;
}
void module_io_service(uint32_t now)
{
    BusResult result;
    if(!diag && (state==CONVERT || state==READ_FRAME) &&
       now-conversion_stamp>=DHT_BUSY_LIMIT_TICKS) {
        module_bus_cancel();waiting=0U;fail(DHT_BUSY_TIMEOUT,now);return;
    }
    if(sensor_view.has_sample && now-sensor_view.last_good_tick>=DHT_STALE_TICKS)
        sensor_view.valid=0U;
    if(waiting) {
        result=waiting==1U?module_bus_poll():BUS_PENDING;
        if(result==BUS_PENDING && now-transfer_stamp<MODULE_TRANSFER_TICKS)return;
        if(result==BUS_PENDING){module_bus_cancel();result=BUS_TIMEOUT;}
        waiting=0U;
        if(diag) {
            i2c_scan_result[i2c_scan_address]=(uint8_t)result;
            if(++i2c_scan_address>0x77U)i2c_scan_done=1U;
            return;
        }
        if(result!=BUS_OK) {
            fail(result==BUS_NACK?DHT_BUS_NACK:result==BUS_TIMEOUT?DHT_BUS_TIMEOUT:DHT_BUS_ERROR,now);
            return;
        }
        switch(state) {
        case STATUS_CMD: state=STATUS_READ; break;
        case STATUS_READ:
            if((buf[0]&0x18U)!=0x18U){fail(DHT_CAL_REQUIRED,now);return;}
            state=SETTLE;stamp=now;break;
        case TRIGGER:state=CONVERT;stamp=conversion_stamp=now;break;
        case READ_FRAME:
            if(buf[0]&0x80U) {
                if(now-conversion_stamp>=DHT_BUSY_LIMIT_TICKS){fail(DHT_BUSY_TIMEOUT,now);return;}
                state=CONVERT;stamp=now;return;
            }
            if((buf[0]&0x18U)!=0x18U){fail(DHT_CAL_REQUIRED,now);return;}
            if(crc8(buf)!=buf[6]){fail(DHT_CRC_ERROR,now);return;}
            {
                uint32_t rh=((uint32_t)buf[1]<<12U)|((uint32_t)buf[2]<<4U)|(buf[3]>>4U);
                uint32_t t=((uint32_t)(buf[3]&15U)<<16U)|((uint32_t)buf[4]<<8U)|buf[5];
                sensor_view.humidity_centi=(uint32_t)(((uint64_t)rh*10000U)>>20U);
                sensor_view.temperature_centi=(int32_t)(((uint64_t)t*20000U)>>20U)-5000;
            }
            sensor_view.last_good_tick=now; ++sensor_view.samples;
            sensor_view.has_sample=sensor_view.valid=1U; sensor_view.error=DHT_OK;
            state=REST;stamp=now;break;
        default:break;
        }
        return;
    }
    if(diag) {
        if(i2c_scan_done && i2c_scan_request) {
            unsigned i;for(i=0;i<128U;++i)i2c_scan_result[i]=0U;
            i2c_scan_request=i2c_scan_done=0U;i2c_scan_address=8U;
        }
        if(!i2c_scan_done)begin(BUS_PROBE,i2c_scan_address,0U,now);
        return;
    }
    switch(state) {
    case BOOT:if(now-stamp<DHT_POWER_TICKS)return;state=STATUS_CMD;break;
    case REST:if(now-stamp<DHT_PERIOD_TICKS)return;state=STATUS_CMD;break;
    case SETTLE:if(now-stamp<DHT_SETTLE_TICKS)return;state=TRIGGER;break;
    case CONVERT:if(now-stamp<DHT_CONVERT_TICKS)return;state=READ_FRAME;break;
    default:break;
    }
    if(state==STATUS_CMD){buf[0]=0x71U;begin(BUS_TX,DHT20_ADDRESS7,1U,now);}
    else if(state==STATUS_READ)begin(BUS_RX,DHT20_ADDRESS7,1U,now);
    else if(state==TRIGGER){buf[0]=0xacU;buf[1]=0x33U;buf[2]=0U;begin(BUS_TX,DHT20_ADDRESS7,3U,now);}
    else if(state==READ_FRAME)begin(BUS_RX,DHT20_ADDRESS7,7U,now);
}
