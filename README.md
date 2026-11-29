# CO3009 Traffic Light Controller

A two-direction traffic light controller for the XNUCLEO-F103RB.

The project includes an O(1) scheduler, software timers, and Automatic, Manual and Tuning modes. Host tests use the same source files as the firmware modules in `Core/`.

The FSM suite passed all 10 test groups on a PC in this layout. The standalone scheduler suite has been built but has not been run. ARM build and board testing are not confirmed.

See the [scheduler test guide](tests/host/p2/README.md) and [FSM design and tests](tests/host/p3/P3_REPORT.md) for test commands and provisional design choices.

Firmware build and flashing instructions will be added during integration.
