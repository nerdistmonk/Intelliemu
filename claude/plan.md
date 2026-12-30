# Master Design Plan

## Project Description

Intelliemu is a standalone Mattel Intellivision emulator for GNU/Linux (SDL3), based on FreeIntv. Current goal: bring it up to current standards without changing how games behave.

## How it fits together

- `src/`: the emulator core, built as `intelliemu.so` with the libretro interface (the project started as a libretro core).
- `standalone/`: the SDL3 program. It loads the core at runtime; SDL keyboard/gamepad input reaches the core through libretro callbacks and button IDs. Keep this interface.
- `jzutils/`: fork of the AS1600/jzintv development tools.
- `tests/`: headless replay of games, used to prove behavior is unchanged.

## Resume here

- Steps 1 (safety net), 2 (real bugs), 3 (warnings) and 4 (build) are done. Step 5 needs asking first.
- `jzutils` (separate build): warning-free at `-O0`/`-O2` and under ASan/UBSan (`test.sh` plus `.int` games, leak check off). A failed memory request now ends the tool with "out of memory" (`src/plat/oom.h`, force-included). Still open under `-fanalyzer`: 41 distinct reports (27 leaks, 14 others). The 14 others were checked and are false alarms (lexer state table searched exhaustively, the rest by reading the code). Leak detector over 217 games: fixed `as1600` messages and `intvname` names/cfg path, plus a `dis1600` double free that segfaulted on Super Cobra. Still leaking: `dis1600` picture comments (`exec_interp.c`). The other analyzer leak reports were not reproduced. Not caused by this: `dis1600` output failed to reassemble for 201 of 217 games. Fixed: operand names now get `EQU` definitions and `SKIP` is written as a `DECLE`; 168 games rebuild matching (ignoring padding) and 18 more are cut at 32K (probably need a `.cfg`). Still open: 18 games rebuild with wrong bytes without any warning (`BIDECLE` drops high bytes, words lost after some items), and `dis1600` stops with an error on 13.
- Build switches: `INTELLIEMU_SANITIZE=ON`, `INTELLIEMU_ANALYZER=ON`. Release is `-O2`, Debug is `-O0`.
- Ready to use binaries of GCC 16 Lite, GDB and Retro68 are available on the MonkDevKit repo, only pull down what you need for a given project.

## Milestones

1. Safety net: replay every game headless with scripted input and record picture and sound fingerprints. Later changes must match.
2. Real bugs: ASan/UBSan across the game library, then fuzz ROM, cfg, settings and save-state loading.
3. Warnings: fix what is left, reproducing suspected bugs first.
4. Build: consistent `-O0`/`-O2` and the full warning set in CMake.
5. Later, ask first: remove other libretro extras the standalone never uses. The overlay screen, `stb_image.h` and the RetroArch option tables are already gone.

## Testing

- Game library is supplied by the user and is never committed.
- Replay: configure with `-DINTELLIEMU_TESTS=ON`, then `tests/replay.sh <build-dir> <bios-dir> <out-file> <rom-dir>...`. Run before and after a change and `diff` the two files. The BIOS folder needs `exec.bin`, `grom.bin`, `ecs.bin`.
- Baseline at commit 2ea1565: 236 cartridges, no crashes, identical results on repeat and between `-O0` and `-O2`. Only `bankworld.rom` shows a frozen picture (expected: it needs `bin/cfg`).
- Set `REPLAY_STATE=1` to also save and reload the state every 7 frames; compare it only with another `REPLAY_STATE=1` run.
- Replay does not cover the SDL program itself (menus, remapping, window handling) or the ECS keyboard.
- Warning baseline before any changes (GCC 16.2.0): 105 at `-O0`, 134 at `-O2` (100 are in `stb_image.h`), 128 with `-fanalyzer`. Now: 0, 0, 0.

## Open Items (Bugs/Decisions go here)

Step 2 results: 236 cartridges clean under ASan/UBSan. Fuzzing and code review found three bugs, all fixed with no change to replay output:

- `bankswitch.c`: a huge `.cfg` `[mapping]`/`[preload]` target wrapped the range check and crashed. Now the load fails.
- `cart.c` (`readWord`): read one entry past a full 128 KiB image. Now there is a spare zero entry.
- Save states: fields used as positions or lengths are now checked; a bad file is rejected before anything is restored (`*StateValid` in `stic.c`, `psg.c`, `ivoice.c`). A new field of that kind needs a check too.

Checked, not a bug: save states omit the bankswitch page/bank registers, but each register write is copied into `Memory[]` at once, which is saved. Save then resume in a fresh core matched on 8 bankswitch carts. This stops being true if anything re-reads those registers after a load.

Seen at runtime, not fixed (GUI test with a broken PipeWire setup: no working session manager or output):

- Opening a ROM blocks in `SDL_OpenAudioDevice` (`audio_open`, under `open_rom`), so the window stays blank and ignores `SIGTERM`; only `kill -9` ends it. Not expected on a healthy desktop.

`jzutils` bugs confirmed under ASan/UBSan and fixed (none of this code is in the emulator):

- `split_rom` crashed on a filename with no `.`.
- A damaged `.rom` was read past its end.
- `.cfg` handling: an address that wrapped the range check wrote outside the image (now skipped with a message); spans past the end of the file caused use-after-scope, a null crash (writable span listed first) or an assert (writable span listed later).
- `as1600`: integer overflows, a negative shift, and a `MACRO` without a name. `as1600.tab.c` was edited by hand; its `.y` source is not in the repo.

- `as1600`: a self-calling macro that grew its line effectively never finished (the 400,000 loop limit in `strfifo.h` is reached far too slowly). Expanded lines are now limited to 16 KiB (`MAX_EXPANDED_LINE`); errors in 2.6 s, about 49 s under sanitizers.

Still open: the remaining `-fanalyzer` reports are not reproduced. 1500 mutations per case found no crashes; `jzfuzz` still reports slow `as1600` cases under sanitizers (10 s cutoff), of which one was checked (2.6 s in release).

Still unconfirmed:

- PSG countdown `CountE` can overflow after hours of play if a game never starts an envelope.

## How to work on it

- GUI testing is typically required during development so xorg and wayland (sway) should be available, pipewire is the preferred sound system.
- Ensure background tasks are closed cleanly after serving their purpose rather than being left in a hung state to ensure sandbox stability.
- Projects must build free of warnings using (-Wall -Wextra -Wshadow -Wduplicated-cond -Wduplicated-branches -Wlogical-op -fanalyzer, ASan/UBSan and undefined behavior checks/fuzzing), this includes vendored code.
- Extra warning checks are handled on a case by case basis due to noise (-Wformat=2 -Wnull-dereference -Wold-style-cast -Wuseless-cast -Wconversion, memory leak checks)
- Projects should be built with -00 at first and then ultimately -02 since it reveals more warnings, we also release using -02.
- Projects should be built using the latest versions of it's dependencies, inform the user if the project has become outdated so appropriate fixes can be made.
- Care should be taken to not overload the sandbox, large amounts of bulk commands can crash the sandbox.
