# CO3009 two-road traffic light system

Firmware for the XNUCLEO-F103RB. TIM2 drives a cooperative scheduler with a nominal 10 ms tick. The application implements Auto, Manual and Tuning. DHT20 acquisition and the character LCD share I2C1 without a blocking LCD command or transfer in the scheduler callback.

## Project and build

| Path | Purpose |
|---|---|
| `Core/Inc`, `Core/Src` | configuration, scheduler, FSMs, hardware adapters and display |
| `Core/Startup`, `Drivers`, `STM32F103RBTX_FLASH.ld` | startup, STM32 HAL/CMSIS, memory layout |
| `CO3009_TrafficLight_2453078.ioc`, `.project`, `.cproject`, `.settings/` | reproducible CubeIDE project |
| `tests/host/` | host tests, separate from the firmware |

1. Import the repository into the native STM32CubeIDE using **File → Open Projects from File System**. Keep STM32F103RB, SYS Debug **Serial Wire**, I2C1 remapped to PB8/PB9 and TIM2. The existing project uses STM32Cube FW_F1 V1.8.7.
2. Set **Build Configurations → Set Active → Diagnostic** and **Clean + Build**. Expected artifact: `Diagnostic/CO3009_TrafficLight_2453078.elf`. Repeat for `Application/CO3009_TrafficLight_2453078.elf`. These two configurations define `FW_DIAGNOSTIC=1` and `0`, respectively. Both retain debug symbols (`-g3`) for the live settings below; Application keeps size optimization (`-Os`).
3. Flash via ST-LINK SWD. Use the ELF associated with the active build when debugging. Confirm target and ELF before starting. A HEX is optional for programming, but keep the ELF and imported project for watch variables. Build outputs are not tracked in Git.

## First kit session

Use the board's Grove labels: light modules D3/D4 and D5/D6, button modules D7/D8 and D9/D10, DHT20 and LCD on red I2C slots. Verify lead orientation and module supply before powering. The original GPIO and timer configuration is already in the IOC.

1. Flash **Diagnostic**. PA5 toggles every 500 ms, PC9 every 1000 ms, and `diag_one_shot_count` becomes 1 after 3 s. Use `board_raw_buttons` to record the GPIO level held by each key (bit 0 = button 1, bit 4 = USER). With one light module connected at a time, set `diag_road` to 0 or 1, set `diag_bits` to 0..3 and then write `diag_request=1`. Record what each value shows. Encoding is **A + 2 × B**. Avoid relying on the power-on raw level as a verified light color.
2. Inspect `i2c_scan_done` and `i2c_scan_result[address]`: value 1 means ACK. To rescan, write `i2c_scan_request=1` and resume. Identify the LCD by controller/module marking, not by address alone. If necessary scan modules individually. 0x38 is the DHT20 protocol address; a display sharing it must be re-addressed or separated from that bus.
3. For an LCD-only test in Diagnostic, set `kit_lcd` and request 2 as below: expect `CO3009 DIAG / LCD CHECK`. For full operation, flash **Application**, enter measured values in `kit_board` and the selected display in `kit_lcd`, then apply. Stop modifying the fields before setting the request; firmware consumes it while running. If the debugger requires execution to pause for writes, resume after editing.
4. Once verified, store the confirmed values in `BOARD_CONFIG` in `Core/Inc/board_config.h` and `KIT_LCD_DEFAULT` in `Core/Inc/kit_config.h`, rebuild Application, and flash it to check a normal reset. Runtime settings are RAM-only.

### Live settings

| Field | Value |
|---|---|
| `kit_board.pressed[0..4]` | level when pressed, in BTN1–BTN4, USER order |
| `kit_board.lamps[0..1][0..2]` | measured A + 2×B codes in **RED, GREEN, AMBER** order, one row per road |
| `kit_board.confirmed` | set 1 after filling all preceding fields |
| `kit_lcd.profile` | 0 disabled, 1 HD44780 with PCF8574 backpack, 2 Grove text 16×2, 3 Grove RGB V4, 4 Grove RGB V5 |
| `kit_lcd.address` | measured **7-bit** address; standard Grove profile expects 0x3E |
| `kit_lcd.rs/enable/data[0..3]/backlight` | PCF only, verify against backpack: suggested defaults are 0/2/{4,5,6,7}/3; R/W remains low. `backlight_active_high=1` for a verified active-high backpack |
| `kit_apply` | 1 apply board, 2 apply LCD, 3 apply both; use 1 or 3 in Application. A live board map is accepted once per reset. |
| `kit_result`, `lcd_status` | result: 1 applied, 2 invalid, 3 app init failure. LCD: 0 off, 1 starting, 2 ready, 3 I/O error. |

PCF8574 and PCF8574A use the same backpack logic with different address ranges. The RGB profiles use separate backlight controllers; select the actual revision. For an unsupported module, keep the LCD disabled and identify its interface before writing to it.

## Operation

With a confirmed profile Application starts in Auto. BTN1 cycles Auto → Manual → Tuning → Auto. BTN2 advances a manual phase, or selects the color in Tuning. BTN3/BTN4 increase/decrease the selected duration; USER validates it and returns to Auto if allowed. The current policy uses a one-second increment and requires red = green + amber; invalid drafts do not change the running cycle. Mode changes are protected against two green roads. The LCD shows valid DHT20 values in Auto/Manual, and the current draft value in Tuning. A missing or stale sample is labeled instead of displaying fake data. Confirm these controls against any separately issued course specification.

## Verification and scope

Baseline host results reported from the separate P4C review: scheduler 13/13, FSM 10/10, GPIO adapter 6/6 and DHT20/scan 7/7, using simulated devices. These results do not validate the kit patch. On 2026-12-02, the new LCD and Diagnostic/Application bring-up tests and the updated GPIO tests compiled and passed MSVC static analysis (`/W4 /WX /analyze`). Their executables were not run because of the previously recorded execution-policy restriction; no new host runtime PASS is claimed. To run on a permitted host, use `tests\host\kit\run_host.cmd` from a Visual Studio Developer Command Prompt and `tests\host\p4b\run_host.cmd` for the GPIO tests.

On 2026-12-02, native STM32CubeIDE 1.7.0 Clean + Build passed for the final kit source in both Diagnostic and Application, each with 0 errors and 0 warnings. Both use the existing bundled ARM toolchain and STM32F103RB startup/linker. These are new builds, separate from the earlier P4C baseline. The kit revision, electrical mappings and actual LCD remain unverified. Proteus is outside this validation plan; no board has been flashed or tested for this revision.

See the [P2 tests](tests/host/p2/README.md), [FSM design](tests/host/p3/P3_REPORT.md) and [prior P4C verification](tests/host/p4c/README.md). Historic P4C logs describe the old RAM-only display and Windows test policy; the latest supported settings and scope are in this README.

References: [Seeed Grove 16×2 LCD](https://wiki.seeedstudio.com/Grove-16x2_LCD_Series/), [Seeed Grove RGB](https://wiki.seeedstudio.com/Grove-LCD_RGB_Backlight/), [PCF8574/PCF8574A addressing](https://www.ti.com/pdfs/logic/pcf8574clip.pdf), [STM32 ES096 §2.8.2](https://www.st.com/resource/en/errata_sheet/CD00190234-.pdf#page=17).
