# P4B integration and verification

## Runtime and interrupt ownership

Generated HAL initialization configures GPIO, I2C1 and TIM2. firmware_init initializes the scheduler, software timers and board adapter, initializes the application only with a valid measured map, then registers tasks. Only after success does main clear the TIM2 counter/update flag and call HAL_TIM_Base_Start_IT. The generated TIM2_IRQHandler calls HAL_TIM_IRQHandler. HAL_TIM_PeriodElapsedCallback checks Instance == TIM2 and calls only SCH_Update. Main repeatedly calls firmware_dispatch, without HAL_Delay.

The periodic service calls board_poll, timerRun and the selected application/diagnostic function in order. Diagnostic blink toggles PA5/PC9 every 50 ticks (nominal 500 ms between edges); this does not assume LED active polarity. No P4B task transfers I2C data. lcd_show updates board_lcd_view in RAM only.

The unchanged scheduler protects its volatile queue, count, tick, debt and error state with PRIMASK critical sections in main APIs. The previous interrupt mask is restored. Dispatch releases the mask before calling tasks. SCH_Update remains O(1), with no loops or callbacks. Initialization occurs with TIM2 stopped. Software timers, debounce, FSM and GPIO adapters have only main-context writers. Volatile diagnostic/mailbox fields support debugger observation; they are not synchronization for future ISR writers.

## Hardware configuration

All electrical choices are in Core/Inc/board_config.h. UNKNOWN values are intentional. Fill five measured pressed levels (BTN_1 through BTN_USER) with 0/1. Fill each road's RED/GREEN/AMBER encoding with measured values 0..3: bit 0 is A, bit 1 is B. Each road requires three distinct encodings. Set confirmed=1 only after measuring all entries, then rebuild/reset. Do not force board_ready in the debugger.

Until validation succeeds, Application keeps the tick/service running but does not initialize/run the FSM or command lamps. Existing generated LOW output and NOPULL input settings remain unmeasured; LOW is not a claimed safe/off state. Physical pulls may require an IOC adjustment. No LCD address/controller or lamp-color combination is supplied.

Diagnostic steps when hardware is available:

1. Select Diagnostic. Use the board's confirmed power/SWD arrangement; flashing is not yet tested.
2. Observe board_raw_buttons bits 0..4. Record released/pressed levels for the five buttons. Raw observation works before polarity is known.
3. Test one isolated lamp module at a time. Set diag_road (0/1), diag_bits (0..3), then diag_request=1 last in the debugger. It issues one raw command and clears the request. Repeat explicitly for the truth table. Raw diagnostic commands do not enforce logical colors.
4. Enter measured values in board_config.h and rebuild. A breakpoint on a nonzero buttons_take_press return exposes debounced events; board_last_press is the most recent consumed value and later empty polls clear it.
5. Select Application only after confirmation. Observe g_app and board_lcd_view for Auto/Manual/Tuning. The latter is a RAM snapshot, not LCD output. Existing provisional button roles and durations remain in policy.h.

Debounce uses three tick intervals (proposed 30 ms) after a candidate change with continuous sampling. A key held at boot must first be released stably. Same-tick calls are ignored. An observation gap greater than one tick restarts the interval, so dispatcher catch-up cannot invent electrical samples. Edges coalesce until consumed, without hold repeat; the unchanged FSM still applies action priority and command spacing.

Each lamp's two signals are on GPIOB. One BSRR store updates the pair to avoid intermediate software encodings. The adapter rejects a second logical GREEN. Electrical skew and truth tables still require board tests.

## Build and test commands

CubeIDE: right-click project > Build Configurations > Build Selected; select a configuration and check Clean and Build. Diagnostic defines FW_DIAGNOSTIC=1; Application defines FW_DIAGNOSTIC=0. Both now compile the original FSM sources; P4A exclusions are removed. Firmware roots remain Core/ and Drivers/, excluding host main functions. Recheck configuration names/defines and USER CODE after regeneration.

ELFs: Diagnostic/CO3009_TrafficLight_2453078.elf and Application/CO3009_TrafficLight_2453078.elf. Both were clean-built through the native IDE using `make -j16 all`, with 0 errors and 0 warnings. Application was rebuilt separately to retain a complete log. The headless agent-shell attempt failed to launch make with Illegal System DLL Relocation; its 0-errors footer is not success evidence.

From repository root in Windows PowerShell:

```powershell
& .\tests\host\p4b\run_host.cmd
& .\tests\host\p3\run_host.cmd
```

The host runner uses MSVC C11 /W4 /WX and the actual Core scheduler, timers, FSMs and board_io.c. Only the hardware boundary is mocked. Fixture electrical values are synthetic inputs, not kit settings.

```text
PASS unknown/duplicate map blocks application outputs
PASS bounce, startup hold, one edge per press, consume once
PASS dispatcher gap restarts debounce interval
PASS tick wrap and simultaneous buttons
PASS green interlock for every emitted command
PASS real scheduler/timers/FSM with debounced GPIO fixture
RESULT: 6/6 P4B adapter groups PASS (synthetic electrical fixture)
```

P3 regression: 10/10 PASS. Standalone P2 runtime remains unexecuted. ARM builds do not verify interrupt timing, GPIO or physical debounce. Proteus and board tests remain pending. P4C should replace the RAM-only LCD boundary with nonblocking display/sensor work while keeping all task callbacks outside ISR context.
