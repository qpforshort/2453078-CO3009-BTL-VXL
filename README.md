# CO3009 Traffic Light Controller

A two-direction traffic light controller for the XNUCLEO-F103RB.

The project includes an O(1) scheduler, software timers, and Automatic, Manual and Tuning modes. Host tests compile the same modules in `Core/`.

The STM32CubeIDE project targets STM32F103RBTx (128 KB Flash, 20 KB RAM). It was generated with the NUCLEO-F103RB Board Selector. The peripheral assignments follow the course kit diagram; the board preset does not confirm the wiring of the physical XNUCLEO kit.

To build, import the repository with **File > Import > General > Existing Projects into Workspace** in STM32CubeIDE. Select `CO3009_TrafficLight_2453078`, activate **Debug**, then use **Clean Project** and **Build Project**. The verified environment is STM32CubeIDE 1.7.0 with STM32Cube FW_F1 V1.8.7. The output is `Debug/CO3009_TrafficLight_2453078.elf`.

The configuration keeps Serial Wire, frees PB3/PB4 for lamp outputs, keeps PB6 as a button input, and remaps I2C1 to PB8/PB9 at 100 kHz. HSI and APB1 run at a nominal 8 MHz with APB1 divided by 1. TIM2 uses PSC 7999 and ARR 9: `(7999 + 1) * (9 + 1) / 8000000 = 10 ms`. Its NVIC interrupt is enabled.

This is a peripheral configuration baseline. TIM2 is not started and the scheduler is not connected to it yet. `global.c`, `fsm_automatic.c`, `fsm_manual.c` and `fsm_tuning.c` are excluded from both firmware configurations until real application I/O is implemented. They remain available to host tests. Firmware source roots are only `Core/` and `Drivers/`; `tests/` is outside the firmware build. Check these settings after regenerating code.

Output LOW and input NOPULL are provisional. Lamp encodings, button and LED polarity, bus pull-ups, and LCD type/address still require hardware checks. No flashing procedure is confirmed yet.

Verification as of 2026-11-30:

- Host: the FSM suite previously passed 10/10 groups in this layout. The standalone scheduler suite built but has not run. Host tests were not rerun for this configuration change.
- ARM: the Debug configuration baseline built with 0 errors and 0 warnings. Scheduler and software timer sources compiled for ARM. This is not a complete application build; Release was not built.
- Proteus: not tested.
- Board: not tested.

See the [scheduler test guide](tests/host/p2/README.md) and [FSM design and tests](tests/host/p3/P3_REPORT.md) for host test commands and provisional design choices.
