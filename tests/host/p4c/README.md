# P4C I2C, DHT20 and LCD boundary

## Sources and configuration

Protocol reference: [Aosong DHT20 V1.0, sections 7-8](https://www.aosong.com/userfiles/files/media/Data%20Sheet%20DHT20%20%20A1.pdf). The manufacturer defines address 0x38, status command 0x71, trigger AC/33/00, startup/settling/conversion waits, busy/calibration bits, CRC8 and 20-bit conversion formulas. Address 0x38 is a documented protocol constant, not a scan observation. Status write/read interpretation was cross-checked with the [Zephyr DHT20 implementation](https://github.com/zephyrproject-rtos/zephyr/blob/main/drivers/sensor/aosong/dht20/dht20.c). No sensor measurements are embedded in firmware.

All module addresses and timing choices are in Core/Inc/module_config.h. LCD_ADDRESS7=0 is an unknown sentinel, never a bus destination. LCD_MODEL_KNOWN=0 and lcd_unavailable=1 document the missing driver. Changing those constants alone does not implement an LCD driver.

## Runtime

firmware_dispatch dispatches one scheduler task, then advances one cooperative module step. module_bus.c owns I2C1 after generated initialization. It polls registers without spin loops or HAL blocking transfers. Each call returns after a bounded state step, including while a device NACKs or holds the bus. I2C NVIC interrupts remain disabled; the existing TIM2 callback is unchanged. Only short ACK/ADDR/STOP/data sequences save/restore PRIMASK. Bus reset restores the configured timing registers; it does not pulse SCL or claim recovery from a physically held bus.

The port supports address-only probes, writes and the 1/3/7-byte reads needed here. It waits for STOP/bus release before reporting completion. Arbitration/bus errors abort; NACK is distinct; a 30 ms transaction timeout resets the controller. A separate five-tick service guard protects against a port that never completes. This is a single-master bus implementation; another bus user must go through this owner. Do not call HAL I2C transfers independently.

Diagnostic scans once over 7-bit addresses 0x08..0x77. Inspect i2c_scan_result[128], i2c_scan_address and i2c_scan_done in the debugger. Entries: 0 unscanned, 1 ACK, 2 NACK, 3 timeout, 4 bus error. Set i2c_scan_request=1 after completion to rescan. An ACK identifies an address, not a module/controller. No UART was added because none was configured. Probe messages contain no payload or LCD initialization bytes.

Application reads DHT20 even while the separate P4B lamp map is unconfirmed. Startup wait is 11 ticks, settle 2 ticks, conversion 10 ticks; conservative extra time avoids a tick-boundary-shortened minimum delay. The busy deadline is 25 ticks from trigger completion. Sampling/retry waits 200 ticks after the previous result; there is no catch-up burst of conversions. Timing choices use the existing 10 ms tick and unsigned subtraction across wrap.

Watch sensor_view: temperature_centi in 0.01 C, humidity_centi in 0.01 percent RH, error, failures, samples, last_good_tick, has_sample and valid. has_sample indicates a prior successful read; valid is cleared immediately on a read error or after 500 ticks without fresh data. Numeric fields may retain the last good value, so always inspect validity. Zero-initialized fields before has_sample=1 are not measurements. CRC is checked before publishing. Errors distinguish NACK, timeout, bus failure, missing calibration, persistent busy and CRC corruption.

If calibration status is invalid, the driver reports DHT_CAL_REQUIRED and retries later; it does not write undocumented recovery registers. Automatic calibration recovery is not implemented. Confirm the exact module/recovery routine if this condition occurs on the kit.

## LCD is incomplete

The existing lcd_show(const AppState *) API and board_lcd_view RAM snapshot are preserved. sensor_view supplies separate temperature/humidity/error data. No LCD initialization or render commands are sent. Minimum information required: front/back module markings or controller/backpack model, row/column dimensions, measured 7-bit address, and backpack-to-LCD bit mapping (including backlight polarity). Scan alone cannot supply this mapping. A future driver must share this bus owner and render incrementally.

## Verification and commands

Both native CubeIDE configurations were clean-built with `make -j16 all`: Diagnostic and Application, each 0 errors/0 warnings. ELFs are Diagnostic/CO3009_TrafficLight_2453078.elf and Application/CO3009_TrafficLight_2453078.elf. Select a configuration via project > Build Configurations > Build Selected, with Clean and Build checked. Core/ and Drivers/ remain firmware inputs; tests/ stays outside. The genuine IOC, pins, scheduler, timer, FSMs and TIM2 ISR are unchanged.

From repository root:

```powershell
& .\tests\host\p4c\run_host.cmd
```

Host compile/link passed, and MSVC /W4 /WX /analyze passed after correcting the synthetic vector CRC to 0x23 using an independent Python calculation. Device Guard blocked the suite executable before tests ran. Expected 7 groups cover protocol order/minimum waits/conversion, CRC rejection, busy deadline, wrap/stale data, NACK/calibration, scan/restart and scheduled task progress under a stuck mock bus. These are **test definitions, not runtime PASS results**. The harness mocks the transaction boundary; it does not emulate STM32 electrical/register side effects. Original P2 runtime is still unexecuted; prior P3 10/10 and P4B 6/6 are historical. Proteus and board tests have not run.

## Three kit checks

1. Verify voltage/pull-ups and wiring, run Diagnostic scan, identify each module separately and obtain the LCD model/dimensions/mapping above.
2. Run Application DHT20 reads; verify plausible real readings, CRC/status, unplug/NACK and bus-timeout behavior while measuring light tick/latency. Handle calibration-required status using the verified module routine if necessary.
3. Finish the identified LCD driver, then test temperature/humidity, stale/error indication and Tuning display together with the confirmed lamp/button configuration.
