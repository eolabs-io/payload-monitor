# payload-monitor

Firmware for the NXP FRDM-RW612. See `README.md` for layout and build steps.

## Language

Our code must be C++ (C++20, no exceptions, no RTTI). NXP's SDK and the files
copied into `board/` stay C. `app/hal/fault.h` is included by both. NXP headers that
do not say they are C go through `app/hal/network/nxp_network.hpp` or `extern "C"`.

- Write objects, not C in C++: state is private to the class that owns it, and
  objects are given what they use in their constructor. The only global object is
  `payload_monitor`. Free functions are for stateless helpers and C callbacks.
- `app/core/` reaches hardware through interfaces (`I2cBus`, `Timer`, `Connection`,
  `TimeServer`, `UtcSource`, `Watchdog`, `FirmwareStore`, `FirmwareSource`). A new sensor derives from `Sensor` and joins the
  list in `app/payload_monitor.hpp`.
- Something that may be missing is a `std::optional`, not a flag and a value.
- A task waits with `sleep_ms`, and calls `promise_within` before anything that may take
  longer than a usual step. Otherwise the watchdog restarts the chip.
- No memory from the heap in our code, apart from cJSON; text goes in `Text<Size>`.
- Types are `CamelCase`; functions, variables and constants are `snake_case`.

## Scope of ub-mode

- **Applies to** code we write here: `app/`, `config/`, `tests/`, `simulator/` and the scripts.
- **SDK is read-only.** Never edit, refactor or run the ub-mode tools on
  `../mcuxsdk-26.12`. It is NXP's code, pinned to v26.12.00. Work around SDK bugs
  in this repo so the SDK can still be upgraded cleanly.
- **`bootloader/` adds to NXP's bootloader**, which is built from the SDK as it is.
  `public_key.c` is generated. Never commit the signing key.
- **`board/` holds NXP files copied from the SDK.** Edit them when the board
  setup needs it, and prove the change with a build, but leave them out of the
  crapper, dryer and mutator checks. MCUXpresso Config Tools can overwrite
  generated files such as `pin_mux.c`.

- **crapper, dryer and mutator do not support C++.** Use them on `simulator/*.py`, in a
  copy, because mutator edits files in place. Set `SIMULATOR` to
  `build/tests/simulated_board` and give it
  `--test-command "python3 -B tests/simulator/test_simulate.py"`. For C++, use the
  coverage report from `./test.sh` and hand-made mutations of `app/core/` instead.

## Where files go

`README.md` shows the folders. Do not add source files to the top folder.

- Logic goes in `app/core/`, free of NXP and FreeRTOS headers so it can be unit
  tested on a Mac. It never includes `hal/` or `tasks/`.
- Code that calls NXP's drivers goes in `app/hal/`, behind an interface from
  `app/core/interfaces/` if core uses it.
- C++ headers end in `.hpp`; `.h` is for files that C reads too, and for macros.
- Includes are written from `app/`: `#include "core/instruments/p3t1755.hpp"`.
- A test has the same folder under `tests/` as its code has under `app/`.

## Check

`./test.sh` must pass; it also fails if `app/core/` is not fully covered.
`./build.sh` and `./build.sh flash_release` must both build without warnings.
