# CO3009 Traffic Light Controller

A two-direction traffic light controller for the XNUCLEO-F103RB.

This commit adds an O(1) scheduler and software timers. Host tests use the same source files as the firmware modules in `Core/`.

The scheduler test suite has been built on a PC but has not been run. ARM build and board testing are not confirmed.

See the [host test guide](tests/host/p2/README.md) and [test runner](tests/host/p2/run_host.cmd).

Firmware build and flashing instructions will be added during integration.
