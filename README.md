# CO3009 Traffic Light Controller

A two-direction traffic light controller for the XNUCLEO-F103RB, with an O(1) scheduler, software timers, and Auto, Manual and Tuning modes.

Import this repository as an existing project in STM32CubeIDE. Select **Build Configurations > Set Active > Diagnostic** or **Application**, then **Clean Project** and **Build Project**. Verified environment: STM32CubeIDE 1.7.0 and STM32Cube FW_F1 V1.8.7.

- Diagnostic (`FW_DIAGNOSTIC=1`): LED electrical-level blink, raw button observation, and explicit raw lamp commands through debugger variables.
- Application (`FW_DIAGNOSTIC=0`): debounced buttons and the existing FSMs. **Application output is locked until measured values are entered and confirmed in Core/Inc/board_config.h.** No lamp encoding or button polarity is guessed.

ELFs: `Diagnostic/CO3009_TrafficLight_2453078.elf` and `Application/CO3009_TrafficLight_2453078.elf`. Firmware inputs are Core/ and Drivers/; host tests stay in tests/.

Serial Wire and I2C1 PB8/PB9 are retained. TIM2 has a nominal 10 ms period (8 MHz timer clock, PSC 7999, ARR 9) and starts after initialization. Its callback only calls SCH_Update. Main dispatches tasks without HAL_Delay. LOW/NOPULL startup levels remain provisional. P4C adds cooperative I2C scan in Diagnostic and DHT20 acquisition in Application. LCD output remains RAM-only because its model/address are unknown. See the [P4C guide](tests/host/p4c/README.md).

Verification on 2026-11-30: P4C Diagnostic/Application ARM builds passed with 0 errors/0 warnings. P4C host compile/link and static analysis passed; Device Guard blocked runtime. Previous P4B 6/6 and P3 10/10 host results were not rerun in P4C. The standalone P2 suite previously built but remains unexecuted. Proteus and physical-board tests have not run.

See [P4B integration and tests](tests/host/p4b/README.md), [P2 tests](tests/host/p2/README.md), and [P3 design](tests/host/p3/P3_REPORT.md).
