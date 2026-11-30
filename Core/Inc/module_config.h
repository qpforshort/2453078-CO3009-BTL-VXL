#ifndef MODULE_CONFIG_H
#define MODULE_CONFIG_H
/* Aosong DHT20 V1.0: fixed protocol address, NOT a measured scan result. */
#define DHT20_ADDRESS7 0x38U
#define LCD_ADDRESS7 0U /* Unknown sentinel; never sent to the bus. */
#define LCD_MODEL_KNOWN 0U
/* Scheduler ticks, 10 ms. Extra tick avoids phase-shortened minimum waits. */
#define DHT_POWER_TICKS 11U
#define DHT_SETTLE_TICKS 2U
#define DHT_CONVERT_TICKS 10U
#define DHT_BUSY_LIMIT_TICKS 25U
#define DHT_PERIOD_TICKS 200U
#define DHT_STALE_TICKS 500U
#define MODULE_TRANSFER_TICKS 5U
#define I2C_TRANSFER_TIMEOUT_MS 30U
#endif
