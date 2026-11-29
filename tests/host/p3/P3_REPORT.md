# P3: Automatic, Manual and Tuning FSMs

Author: Pham Minh Quan, student ID 2453078.

## Verification status

The original P3 suite passed 10/10 groups on a PC on 2026-11-28. On 2026-11-29, the relocated runner rebuilt and ran the same suite against the canonical P2/P3 sources in `Core/`: **10/10 groups passed, exit code 0**. The source files, headers and test assertions are byte-identical to their original versions. Only paths, the runner and documentation changed.

The standalone P2 scheduler suite has been built but has not run. Its last execution attempt was blocked by Device Guard. Passing the P3 integration suite does not establish a standalone P2 suite pass. ARM build, flashing and physical-board verification are not confirmed. No hardware drivers or P4 integration are included.

## Requirements and provisional group choices

The previously reviewed `Project_Announcement_CO3009.pdf` (pages 3 and 12-14) and report template (sections 2.1-2.3) require three modes, button control, validated timing adjustment, timer-reset analysis on mode changes, and no simultaneous green signals. The detailed `Project_Group.docx` was unavailable when P3 was implemented. Exact button and timing rules remain unconfirmed.

All editable numeric values, button mappings, priorities, phase definitions and timing validation are centralized in `Core/Inc/policy.h`. They are **proposed group choices, not confirmed course requirements**. The policy comments also record the behavioral choices implemented by the FSMs. Official detailed requirements take precedence when available.

| Proposed choice | Current behavior |
|---|---|
| Startup | Automatic mode, road 1 Red / road 2 Green |
| Default timing | Red 7 s, Green 5 s, Amber 2 s; symmetric roads |
| Range and step | 1-99 s, whole seconds; increment/decrement by 1 s; reject changes beyond a bound without wrapping |
| Valid configuration | Red = Green + Amber; validate range, step and sum without overflow |
| Manual entry | Red/Red; no automatic timeout back to Auto |
| Tuning entry | Red/Red; copy active settings to draft; select Red, then Green, then Amber |
| B1 | Auto to Manual to Tuning; from Tuning, discard draft and return to Auto |
| B2 | Manual: next phase; Tuning: next selected color |
| B3 / B4 | Tuning: increment/decrement selected duration; ignored elsewhere |
| USER | Tuning: apply a valid draft to RAM and return to Auto; reject an invalid draft and remain in Tuning |
| Simultaneous buttons | First applicable action in priority order B1, USER, B2, B3, B4; consume the entire event batch once |
| Burst commands | Accept commands at least 200 ms apart; discard intervening commands without queuing; accept at exactly 200 ms |
| Held buttons and debounce | Input API supplies debounced logical press edges with no hold auto-repeat; the command gap is not an electrical debounce driver |
| Late dispatch | Auto advances at most one phase at the current tick and gives the next phase its full duration; repeated catch-up calls at that tick do not replay phases |

R/G/A below are logical Red/Green/Amber colors, not GPIO encodings. P3 assumes no LCD address/type, button polarity or measured traffic-light pin combination. `NOTICE_SAVED` means the settings were applied in RAM; no Flash persistence is implemented.

## Automatic mode transitions

Software timer 0 controls the phase. Its API accepts milliseconds. A valid symmetric cycle lasts `2 * (G + A)`; each road remains red while the other road is green and then amber.

| State / phase | Road 1 | Road 2 | Timer on entry | Timeout without an accepted B1 |
|---|---|---|---|---|
| A0 / PH_RED_GREEN | Red | Green | G | Enter A1; arm A |
| A1 / PH_RED_AMBER | Red | Amber | A | Enter A2; arm G |
| A2 / PH_GREEN_RED | Green | Red | G | Enter A3; arm A |
| A3 / PH_AMBER_RED | Amber | Red | A | Enter A0; arm G |

In every Auto state, an accepted B1 takes priority over timeout: enter Manual at Red/Red and clear the phase timer and expiry flag. Unused buttons are consumed and do not suppress a due timeout. Otherwise the current phase is held. Late dispatch can lengthen the observed cycle; it does not skip amber or emit rapid phase changes to recover elapsed time.

## Manual mode transitions

| Current state | Accepted B2 | Resulting lights | Timer |
|---|---|---|---|
| M_SAFE / PH_ALL_RED | Enter M0 | Red/Green | Stopped |
| M0 / PH_RED_GREEN | Enter M1 | Red/Amber | Stopped |
| M1 / PH_RED_AMBER | Enter M2 | Green/Red | Stopped |
| M2 / PH_GREEN_RED | Enter M3 | Amber/Red | Stopped |
| M3 / PH_AMBER_RED | Enter M0 | Red/Green | Stopped |

In every Manual state, B1 enters Tuning at Red/Red, copies active settings to draft and selects Red. B1 wins over simultaneous B2. B3, B4, USER and elapsed time do not advance Manual. Stable outputs contain neither Green/Green nor Green/Amber pairs.

## Tuning mode transitions

T_R, T_G and T_A identify the selected duration. Lights remain Red/Red and the phase timer stays stopped while editing. The active configuration is separate from the draft.

| Current state | Event | New state/mode | Draft, active settings and LCD notice | Timer |
|---|---|---|---|---|
| T_R | B2 | T_G | Select Green; show draft | Stopped |
| T_G | B2 | T_A | Select Amber; show draft | Stopped |
| T_A | B2 | T_R | Select Red; show draft | Stopped |
| T_* | B3 within range | Same | Increase draft by 1 s; active unchanged | Stopped |
| T_* | B4 within range | Same | Decrease draft by 1 s; active unchanged | Stopped |
| T_* | B3/B4 beyond a bound | Same | Keep draft and active; NOTICE_RANGE | Stopped |
| T_* | USER, valid draft | Auto A0 | Copy complete draft to active; NOTICE_SAVED; Red/Green | Clear old timer; arm full new G |
| T_* | USER, invalid range/step | Same | Do not apply; NOTICE_RANGE | Stopped |
| T_* | USER, R != G + A | Same | Do not apply; NOTICE_BALANCE | Stopped |
| T_* | B1 | Auto A0 | Discard draft; retain active; NOTICE_CANCELLED; Red/Green | Clear old timer; arm full active G |
| T_* | No accepted action or timeout | Same | No data change | Stopped |

Unused or rate-limited events are consumed and cannot carry over into a new mode. If B1 coincides with an Auto timeout, an accepted B1 changes mode; a rate-limited B1 does not prevent the timeout transition. A notice remains until another action updates it. The LCD API receives a snapshot of mode, phase, active settings, draft, selection and notice; it assumes no physical LCD dimensions.

## Timer reset and output ordering

`app_change_mode` calls `stopTimer(0)` to clear both the old count and expiry flag. Auto entry starts A0 with a full G interval. Manual and Tuning do not arm a phase timer. Mode changes do not create or delete scheduler tasks: `timerRun` and `app_run` remain periodic tasks with period 1 tick. Register `timerRun` first. The application task dispatches only the FSM for the current mode.

`app_output_pair` validates the target pair, then commands road 1 Red, road 2 Red, and finally any non-red target colors. The previous green is removed before the other road receives green. Invalid pairs, including Green/Green, fall back to Red/Red. A later hardware adapter must preserve this command order.

The harness checks for simultaneous green after every `traffic_set` call, including intermediate commands. This verifies logical output ordering, not electrical glitches while changing multiple GPIO pins. Physical signal mapping and driver timing remain unverified.

## Shared source and host runner

| Location | Role |
|---|---|
| Core/Inc and Core/Src: fsm_automatic, fsm_manual, fsm_tuning | Three independent FSM modules with no HAL calls |
| Core/Inc/global.h and Core/Src/global.c | Shared application state, dispatch, validation and safe logical output |
| Core/Inc/policy.h | Provisional choices in one place |
| Core/Inc/app_io.h | Button, light and LCD interface declarations; hardware implementations are pending |
| Core/Src/scheduler.c and software_timer.c | Canonical P2 implementation from commit 2 |
| tests/host/p3/test_host.c | Fake ticks, input/output and interrupt hooks; owns the host main() |

Apply this commit after the scheduler commit. From the repository root in PowerShell:

```powershell
& .\tests\host\p3\run_host.cmd
$LASTEXITCODE
```

The runner uses `cl` from PATH or discovers Visual Studio C++ Build Tools through `vswhere`. It compiles the six real C modules in `Core/Src` and the P3 harness with C11, `/W4 /WX /Od /DSCH_HOST_TEST`, using `Core/Inc` for headers. It writes `test_p3.exe` and build files under the ignored `work/p3-build/` directory. An optional first argument selects another build directory. Its exit code reports build/test success or failure.

Equivalent GCC/Clang commands from the repository root are provided for another host; these commands have not been run in this workspace:

```sh
mkdir -p work/p3-build
cc -std=c11 -Wall -Wextra -Werror -pedantic -DSCH_HOST_TEST -ICore/Inc \
  Core/Src/scheduler.c Core/Src/software_timer.c Core/Src/global.c \
  Core/Src/fsm_automatic.c Core/Src/fsm_manual.c Core/Src/fsm_tuning.c \
  tests/host/p3/test_host.c -o work/p3-build/test_p3
./work/p3-build/test_p3
```

For later firmware integration, initialize the scheduler/software timers, call `app_init()` and check for `SCH_OK`, then register `timerRun` before `app_run`, both with Delay 1 / Period 1. Only `SCH_Update` runs in the TIM2 ISR at the verified 10 ms tick. Button reads, FSMs and LCD calls run in main/task context. The LCD adapter should coalesce unchanged views and return promptly.

Keep `tests/` excluded from every firmware build configuration and do not define `SCH_HOST_TEST` there. The mock I/O implementations and test main() belong only to the host suite. Actual CubeIDE build exclusions cannot be checked before the real project exists. No placeholder `.ioc`, firmware main or hardware driver is supplied.

## Observed host output and expectations

Independent expectations in the harness include Auto transitions at ticks 500/700/1200/1400; rejecting R8/G5/A2; accepting R8/G6/A2; holding the new green for 600 ticks; no time-driven Manual transition; clearing old phase timing on mode changes; no reuse of burst/simultaneous input; and no simultaneous green after any output command.

The relocated runner produced the following output on 2026-11-29 and returned 0:

```text
TRACE auto tick=500 R/A
TRACE auto tick=700 G/R
TRACE auto tick=1200 A/R
TRACE auto tick=1400 R/G; full cycle 14000 ms
PASS auto_full_cycle
PASS manual_valid_pairs
TRACE tuning: rejected R8/G5/A2; accepted R8/G6/A2; green held 600 ticks
PASS tuning_valid_and_invalid
PASS tuning_bounds_and_cancel
PASS switch_during_amber_and_timeout
PASS burst_and_simultaneous_events
TRACE late: first dispatch at 600 -> R/A; next phase at 800 -> G/R
PASS late_dispatch_holds_full_phase
PASS output_command_safety
TRACE mixed: 2000 event batches, 2199 individual light commands checked
PASS mixed_event_sequences
PASS tick_wrap_and_command_gap
RESULT: 10/10 tests PASS; real P2 timers + P3 FSMs; tick=10 ms
```

The mixed sequence uses 2,000 deterministic event batches, not measured switch noise or physical kit input. These tests check state, commands, timing and logical output safety; they are not exhaustive formal verification or electrical debounce testing.
