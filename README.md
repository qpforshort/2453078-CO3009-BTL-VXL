# CO3009 Two-Road Traffic Light System

Author: **Phạm Minh Quân**, student ID **2453078**, GitHub account **qpforshort**.

Course project for Microprocessors and Microcontrollers on the **XNUCLEO-F103RB / STM32F103RB**. Required functions include Automatic, Manual and Timing Adjustment modes, plus DHT20 temperature/humidity display on an I2C LCD. Portable C logic is available; a complete CubeIDE firmware project and hardware integration are still pending.

## Verification status

Recorded on **2026-11-29**:

| Area | Status |
|---|---|
| P1 | Requirements, pin mapping and progress notes exist as internal working documents. |
| P2 | O(1) scheduler, software timers and host tests exist. Host build and static analysis passed in the original layout. Device Guard blocked the standalone P2 executable; **runtime results are not confirmed**. |
| P3 | **10/10 FSM test groups passed on the PC in the original layout**, using the actual P2/P3 logic. |
| Repository relocation | This initialization commit contains only README.md and .gitignore. Source and test relocation will be prepared in separate P2/P3 commits; **tests have not been rerun in the new layout**. |
| ARM build | **Not confirmed.** |
| Physical board | **Not tested.** LCD, DHT20, button polarity and traffic-light signal combinations remain to be verified. |
| P4 | Not implemented. |

P3 integration results do not establish that the standalone P2 suite passed. Button and timing choices that lack confirmation in the detailed course specification remain provisional.

## Repository layout

The intended layout follows section 5.1 of `Template_Report_BTL_CO3009.docx`, with host tests kept separate from firmware. Core and test files will arrive in later commits:

```text
.
|-- .gitignore
|-- README.md
|-- Core/
|   |-- Inc/              # Firmware headers
|   `-- Src/              # Firmware implementation
`-- tests/
    `-- host/
        |-- p2/           # Scheduler/timer tests and runner
        `-- p3/           # FSM tests and runner
```

Keep one canonical implementation of each module in `Core/`. Host runners must compile those same files, without maintaining separate copies of production source. Preserve existing APIs and CubeIDE-generated filenames.

SPEC.md, PIN_MAP.md and PROGRESS.md are internal working documents and are not included in repository commit packages. No additional documentation directory is part of this layout.

## Host tests and firmware integration

After the P2/P3 commits provide the relocated files and updated runners, the intended PowerShell commands from the repository root are:

```powershell
& .\tests\host\p2\run_host.cmd
& .\tests\host\p3\run_host.cmd
```

These commands have not been verified in the new layout. Build artifacts belong in the ignored `work/` directory. A successful build alone is not evidence that tests ran.

Host `test_host.c` files define their own `main()` and mock interfaces. Keep them under `tests/`, exclude that directory from every firmware build configuration, and do not define `SCH_HOST_TEST` in firmware. `.gitignore` does not configure compiler exclusions. Actual firmware build inputs cannot yet be verified without the genuine CubeIDE project.

Add the real CubeIDE `.ioc` at the repository root only when it exists; no placeholder is provided. Retain the required CubeIDE project metadata. ARM build, flashing and physical-board verification remain pending. Official course documents take precedence over provisional design choices.
