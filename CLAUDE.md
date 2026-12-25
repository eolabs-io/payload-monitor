# starfall

Firmware for the NXP FRDM-RW612. See `README.md` for layout and build steps.

## Language

Our code must be C++ (C++20, no exceptions, no RTTI). NXP's SDK and the files
copied into `frdmrw612/` stay C. `fault.h` is included by both. NXP headers that
do not say they are C go through `nxp_network.h` or `extern "C"`.

- Write objects, not C in C++: state is private to the class that owns it, and
  objects are given what they use in their constructor. The only global object is
  `starfall`. Free functions are for stateless helpers and C callbacks.
- `src/` reaches hardware through interfaces (`I2cBus`, `Timer`, `Connection`,
  `TimeServer`, `UtcSource`). A new sensor derives from `Sensor` and joins the
  list in `starfall.h`.
- Something that may be missing is a `std::optional`, not a flag and a value.
- No memory from the heap in our code, apart from cJSON; text goes in `Text<Size>`.
- Types are `CamelCase`; functions, variables and constants are `snake_case`.

## Scope of ub-mode

- **Applies to** code we write here: the `.cpp` and `.h` files in the top folder, `config/`, `src/`, `tests/`, the scripts, and any modules we add.
- **SDK is read-only.** Never edit, refactor or run the ub-mode tools on
  `../mcuxsdk-26.12`. It is NXP's code, pinned to v26.12.00. Work around SDK bugs
  in this repo so the SDK can still be upgraded cleanly.
- **`frdmrw612/` holds NXP files copied from the SDK.** Edit them when the board
  setup needs it, and prove the change with a build, but leave them out of the
  crapper, dryer and mutator checks. MCUXpresso Config Tools can overwrite
  generated files such as `pin_mux.c`.

- **crapper, dryer and mutator do not support C++.** Use them on `server/*.py`, in a
  copy, because mutator edits files in place. Give it
  `--test-command "python3 -B -m unittest test_server"`; running the test file
  directly tests the unchanged server. For C++, use the coverage report from
  `./test.sh` and hand-made mutations of `src/` instead.

Keep logic in `src/` free of NXP headers so it can be unit tested on a Mac.

## Check

`./test.sh` must pass with `src/` fully covered.
`./build.sh` and `./build.sh flash_release` must both build without warnings.
