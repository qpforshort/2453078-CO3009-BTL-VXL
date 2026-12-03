# CO3009 two-road traffic light system

STM32F103RB firmware for the course XNUCLEO kit. This revision aligns the hardware transport with the supplied `CO3009_Traffic_Light_System-main.zip` and peer report. It retains this project's Auto, Manual and Tuning application.

## Build and run

1. Use the existing STM32CubeIDE project. Select **Build Configurations > Set Active > Application** (`FW_DIAGNOSTIC=0`).
2. Refresh the project, then **Project > Clean** and **Build Project**. The application ELF is `Application/CO3009_TrafficLight_2453078.elf`.
3. In the ST-LINK debug configuration, select that Application ELF, then Debug and Resume (F8). Release all buttons during reset.
4. Application starts automatically with the preset below. No debugger edits or initial Diagnostic run are required. The LCD should show `AUTO` and then temperature/humidity when DHT20 has a valid sample; until then it shows `Sensor waiting`.

The separate Diagnostic configuration remains a troubleshooting tool. Its LCD is disabled by default and it does not run the traffic cycle. Do not select it for the application demo. No ELF from an older build is included in this source delivery.

## Hardware preset

| Function | MCU pins / configuration |
|---|---|
| Road 1 A/B | PB3 / PB5 |
| Road 2 A/B | PB4 / PB10 |
| Buttons 1-4 | PA8 / PA9 / PC7 / PB6, active low |
| LCD and DHT20 | I2C1, PB8 SCL / PB9 SDA, 100 kHz |
| LCD | HD44780 via PCF8574, 7-bit address `0x21` |
| Expander | RS=P0, R/W=P1 held low, E=P2, BL=P3 active high, D4-D7=P4-P7 |
| DHT20 | 7-bit address `0x38` |
| SWD | PA13 / PA14; JTAG disabled, explicitly reapplied after I2C remap |
| Clock | HSI / 2 x PLL16 = 64 MHz; APB1=32 MHz, TIM2 clock=64 MHz |
| Scheduler | TIM2 prescaler 6399, period 99: 10 ms |

For both traffic modules, physical A/B levels are 00 off, 01 amber, 10 green, 11 red. The reference packs these as `(A << 1) | B`. This project retains its existing `A + 2*B` encoding, so its RED/GREEN/AMBER arrays remain `{3,1,2}`. The electrical levels are identical; copying numeric codes across these encodings would swap green and amber.

The reference does not use the PC13 USER button for its application. This project's existing USER-save behavior is retained: it learns the opposite of the stable released level at boot. No manual polarity entry is required; leave USER released during reset. PA5/PC9 diagnostic LEDs retain their existing roles.

## LCD and bus changes

`module_bus.c` now uses the bundled `HAL_I2C_Master_Transmit`, `HAL_I2C_Master_Receive` and `HAL_I2C_IsDeviceReady`, following the reference's polling approach. Each PCF nibble is a separate three-byte E-low/high/low transaction. The first four initialization nibbles are 3,3,3,2, followed by bytes 0x28,0x08,0x01,0x06,0x0C. The existing LCD state machine owns the bus until both nibbles finish and restarts setup after an error.

All HAL I2C calls execute in foreground code, never in TIM2's interrupt. They use the reference's 2 ms timeout argument. This is not a hard execution-time bound: the bundled HAL has additional BUSY waits. The previous register-level transport and its peripheral-reset-on-cancel path are replaced. A disconnected or stuck bus can still delay foreground work; no hard real-time guarantee is claimed.

## Controls

BTN1 cycles Auto, Manual and Tuning. BTN2 advances Manual or selects a color in Tuning. BTN3/BTN4 change the duration. USER saves a valid draft and returns to Auto; red must equal green plus amber. This patch changes the hardware integration, not the peer team's different FSM/control policy.

## Verification for this revision

On 2026-12-03, host GCC checks passed: HAL adapter tests, PCF initialization and text decoding, low-nibble failure/recovery, Application/Diagnostic integration, P4B 7/7 and P4C 7/7. The HAL adapter tests use HAL stubs; the other host fixtures also simulate devices. Traffic/button pins were compared with the supplied reference and the .ioc TIM2 calculation was checked. Changed hardware files passed syntax checking against the bundled STM32 HAL/CMSIS headers using the host compiler.

A native ARM/CubeIDE build and physical operation have NOT been verified for this revision. Earlier build results apply to the earlier source, not this patch. Build the new source in CubeIDE and observe the kit before reporting hardware success. The current symptom's root cause has not been established by a hardware trace.

Hardware references: supplied peer report, Tables 3.1-3.2 and section 3.3.4; supplied reference ZIP commit cab6237e06ad80d2889730ee39b13d0b451c25bf. Base project ZIP commit 4bdacd7eaba605eab42ae5e8c5e6527645d48907. Reference material guides configuration; its board results are not measurements of this project.
