#ifndef MODULE_IO_H
#define MODULE_IO_H
#include <stdint.h>
typedef enum {BUS_PENDING, BUS_OK, BUS_NACK, BUS_TIMEOUT, BUS_ERROR} BusResult;
typedef enum {BUS_PROBE, BUS_TX, BUS_RX} BusOperation;
/* One main-owned transaction. Buffer remains alive until result or cancel. */
uint8_t module_bus_start(BusOperation op,uint8_t address,uint8_t *data,uint8_t length);
BusResult module_bus_poll(void);
void module_bus_cancel(void);
void module_io_init(uint32_t now,uint8_t diagnostic);
void module_io_service(uint32_t now);
typedef enum {DHT_STARTING,DHT_OK,DHT_BUS_NACK,DHT_BUS_TIMEOUT,DHT_BUS_ERROR,
              DHT_CAL_REQUIRED,DHT_BUSY_TIMEOUT,DHT_CRC_ERROR} DhtError;
typedef struct {
    int32_t temperature_centi;
    uint32_t humidity_centi, last_good_tick, samples, failures;
    uint8_t has_sample, valid;
    DhtError error;
} SensorView;
extern volatile SensorView sensor_view;
/* 0=not scanned, 1=ACK, 2=NACK, 3=timeout, 4=bus error. */
extern volatile uint8_t i2c_scan_result[128], i2c_scan_address;
extern volatile uint8_t i2c_scan_done, i2c_scan_request;
extern volatile uint8_t lcd_unavailable;
#endif
