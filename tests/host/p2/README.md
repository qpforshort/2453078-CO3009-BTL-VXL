# P2 Scheduler and Software Timer

Author: Pham Minh Quan, student ID 2453078.

The host suite compiles the canonical implementation in `Core/Src` with headers from `Core/Inc`. The test harness supplies fake ticks and interrupt-mask hooks. It does not replace the scheduling or timer algorithms. Production source, headers and test assertions are unchanged from the original P2 files; only their locations and runner paths have changed.

## Verification status

In the original layout, MSVC 19.51.36257 compiled and linked the host suite with `/std:c11 /W4 /WX`, and static analysis with `/analyze` passed without warnings. Device Guard blocked `test_host.exe`, so the standalone P2 runtime suite was not confirmed.

On 2026-11-29, the relocated runner compiled and linked successfully with `/std:c11 /W4 /WX`. Device Guard again blocked the generated `work/p2-build/test_host.exe`; the runner returned **4551**. No test-group PASS/FAIL output was produced, so **P2 runtime remains unconfirmed**. Static analysis was not rerun after relocation; the production and test files are byte-identical to their original versions.

ARM build and physical-board tests are not confirmed. P3's 10/10 passing groups in the original layout do not establish a standalone P2 suite pass. P3 has not been relocated or retested in this commit.

## Run on Windows

From the repository root in PowerShell:

```powershell
& .\tests\host\p2\run_host.cmd
$LASTEXITCODE
```

The runner uses `cl` from PATH or finds Visual Studio C++ Build Tools with `vswhere`, then initializes the x64 compiler environment. It compiles `Core/Src/scheduler.c`, `Core/Src/software_timer.c` and this directory's `test_host.c`, using `Core/Inc` and `SCH_HOST_TEST`. Objects and `test_host.exe` go into the ignored `work/p2-build/` directory. An optional first argument selects another build directory. The runner returns the build/test failure code or zero after successful tests.

If execution is blocked by Device Guard, the build result alone is not a runtime pass. Run on a host permitted by the organization's policy or ask its administrator to authorize execution; do not disable the policy.

With GCC or Clang on an authorized host, run from the repository root:

```sh
mkdir -p work/p2-build
cc -std=c11 -Wall -Wextra -Werror -pedantic -DSCH_HOST_TEST \
  -ICore/Inc Core/Src/scheduler.c Core/Src/software_timer.c \
  tests/host/p2/test_host.c -o work/p2-build/test_host
./work/p2-build/test_host
```

The GCC/Clang command has not been verified in this workspace.

## Test coverage and expected output

The single-file harness advances fake ticks without sleeping and uses `CHECK` assertions that remain active with `NDEBUG`. It reports each passing group, prints a delayed-dispatch trace, and prints the following only if all checks pass:

```text
RESULT: 13/13 tests PASS; tick=10 ms; real scheduler.c + software_timer.c
```

This is expected output, not a recorded runtime result.

The 13 groups cover periodic tasks; one-shot and zero delay; equal deadlines; deletion at the head, middle and tail; delayed dispatch; queue mutations while late; callback mutations and interrupt boundaries; interval limits, a full queue and overrun; timer rounding, flags and stop; timer lateness and rearming; and tick wraparound.

## Lab 4 versus project Step 4

The comparison uses `Core/Inc/sch.h` and `Core/Src/sch.c` from the supplied `LAB4-Code.zip` (SHA-256 `63e940915437c97e984e71dd6ef0e9686512c4f545c31637ad4341cab58dd909`). The internal specification has no confirmed approval for replacing Step 4's relative delays with absolute deadlines.

| Area | Supplied Lab 4 code | P2, following project Step 4 |
|---|---|---|
| Task timing | Absolute `deadline = ticks + delay`, signed modulo comparisons | Delta queue: head Delay is remaining time; later Delays are gaps from their predecessors |
| Update | Increment the tick clock, O(1) | Increment the clock, update the head or lateness counter, and mark readiness, O(1) |
| Add/delete | Sort by deadline; shift entries on deletion | Subtract deltas on insertion; transfer a deleted entry's gap to its successor |
| Late periodic task | Advance the old deadline by the period | Reinsert with Period relative to the old planned release before settling lateness |
| ISR/main boundary | Main changes the queue; ISR changes the clock | Main protects queue operations because ISR also touches the head and lateness counter |

P2 uses a static array of 16 tasks and preserves `SCH_Init`, `SCH_Add_Task`, `SCH_Delete_Task`, `SCH_Update` and `SCH_Dispatch_Tasks`. `SCH_TICK_MS` is 10. The earlier Lab 4 PDF's array-scanning example is different from the supplied ZIP implementation.

## Timing, lateness and shared data

- Delay and Period use 10 ms ticks. Delay 0 is ready on the next dispatch call; Period 0 is one-shot. Equal releases follow increasing registration ID, including periodic reinsertion.
- `SCH_Update` is O(1): it touches only the clock, the head and a lateness counter; it contains no queue loop and calls no callback. It is the only scheduler API called from the tick ISR.
- Dispatch executes at most one callback per call. Main calls it repeatedly to drain ready work. A callback may add/delete tasks or delete itself, but must not call Init or recursively dispatch.
- When dispatch is late, `late_ticks` measures elapsed ticks beyond the head's planned release. Dispatch removes the head, reinserts periodic work against that old release, then consumes lateness. Add uses `late_ticks + DELAY` so new work is timed from now. Deletion transfers the removed gap to its successor, preserving other releases.
- Catch-up retains every missed release in due order. For A with Delay 2/Period 3, B one-shot at tick 4 and C one-shot at tick 13, first dispatch at tick 11 yields A, B, A, A, A for planned releases 2/4/5/8/11. Those calls actually execute at tick 11; C remains due at 13 and A at 14. This describes the test expectation, not an observed trace.
- Catch-up can cause consecutive callbacks. Keep callbacks short; sustained CPU overload cannot guarantee recovery. No other task is silently shifted to hide lateness.
- Main-side shared-state operations save/restore the prior PRIMASK through `scheduler_port.h`. Callbacks run outside the critical section; normal dispatch runs in main with interrupts enabled. `volatile` does not replace locking. Initialize with the tick interrupt stopped.
- Main-side queue work is O(n), bounded by 16 tasks. Its interrupt-masked duration still needs measurement on the board. The software clock counts serviced interrupts; it cannot reconstruct hardware events coalesced by excessively long masking. Host hooks test logical boundaries, not NVIC timing.
- Delay, Period and lateness are limited to `0x7fffffff` ticks. Excess lateness raises `SCH_ERR_OVERRUN` and stops dispatch/queue mutations until controlled recovery and Init with the timer stopped. Task IDs are not reused within an Init session; ID exhaustion makes Add fail. Errors remain sticky until Init. The tick clock wraps modulo uint32.

## Software timers

`software_timer.c` provides four main/task-only timers through `software_timer_init`, `setTimer`, `stopTimer`, `timerRun` and `timer_flag[]`. Expiry flags latch until rearm, stop or initialization. A zero duration expires immediately; other durations round up to the 10 ms grid without an overflowing `ms + 9` expression.

Register `timerRun` with period 1 tick. It consumes actual elapsed scheduler ticks, so repeated catch-up callbacks at one tick do not shorten a timer. `setTimer` first consumes old elapsed time, then arms the new interval. Flags change in main context, not in the ISR. Synchronize before a complete uint32 clock cycle elapses; the scheduler's lateness bound is already smaller.

## Later STM32 integration

No CubeIDE project or `.ioc` is supplied here. In the genuine STM32F103RB project, use the modules already under `Core/`, define `STM32F103xB`, and use the CMSIS F1 interrupt port. Do not define `SCH_HOST_TEST` in firmware. Keep all of `tests/` excluded from every firmware build configuration: `test_host.c` owns a host `main()` and mock functions. `.gitignore` does not configure firmware build exclusions. Actual build inputs cannot be verified until the real project exists.

After generated GPIO/I2C/TIM2 initialization, while the tick timer is stopped, the later integration sequence is:

```c
SCH_Init();
software_timer_init();
if (SCH_Add_Task(timerRun, 1U, 1U) == SCH_NO_TASK_ID) Error_Handler();
__HAL_TIM_SET_COUNTER(&htim2, 0U);
__HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
if (HAL_TIM_Base_Start_IT(&htim2) != HAL_OK) Error_Handler();
while (1) { SCH_Dispatch_Tasks(); }
```

The HAL callback forwards only the TIM2 tick:

```c
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2) SCH_Update();
}
```

Use a TIM2 internal-clock base timer with its interrupt enabled. Compute PSC/ARR from the real `.ioc` timer clock so that `(PSC + 1) * (ARR + 1) / f_TIM2 = 0.010 s`; no clock value or register setting is assumed here. Do not call `timerRun`, dispatch or application callbacks in the ISR. These snippets are integration guidance only: P4, ARM compilation and board testing have not been performed.
