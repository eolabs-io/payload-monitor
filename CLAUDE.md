# starfall

Firmware for the NXP FRDM-RW612. See `README.md` for layout and build steps.

## Scope of ub-mode

- **Applies to** code we write here: `main.c`, `build.sh`, and any modules we add.
- **SDK is read-only.** Never edit, refactor or run the ub-mode tools on
  `../mcuxsdk-26.12`. It is NXP's code, pinned to v26.12.00. Work around SDK bugs
  in this repo so the SDK can still be upgraded cleanly.
- **`frdmrw612/` holds NXP files copied from the SDK.** Edit them when the board
  setup needs it, and prove the change with a build, but leave them out of the
  crapper, dryer and mutator checks. MCUXpresso Config Tools can overwrite
  generated files such as `pin_mux.c`.

## Check

`./build.sh` and `./build.sh flash_release` must both build without warnings.
