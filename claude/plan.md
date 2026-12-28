# Master Design Plan

## Project Description

## Resume here

- No task is in progress. Ask the user which item to take next.
- The MonkDevKit repo contains two toolchains, one is for 64bit linux and the other is for 68k Mac development.
- GCC 16 is a stripped down build to save on download time, also the latest GDB is available on the repo also.

## Milestones

## Testing and Quirks

- Config: a `#` in front of an `s<slot>d<drive>` line ejects that drive. Verify mounts before trusting results.
- Saves: dynamic folders cannot create new files, and a save to one silently does nothing. To test saves, use a blank ProDOS `.po` image (819200 bytes; no generator is kept in the repo, so create one first) and check free space in the Save dialog ("N free of M K"). GS/OS volumes in these images fill quickly.
- Slow guests: to test paste against a slow guest, set `g_limit_speed = 2` (2.8 MHz). With pacing in place, 580/580 keys matched at that speed. Drops there point to a pacing regression.
- GS/OS menus (Hermes and others) need press-and-hold. A quick click does not open them. Use `xdotool mousedown 1`, sleep about 0.8 s, move, then `xdotool mouseup 1`. In Hermes, the entry is near the bottom of the Apple logo menu. Radio buttons and popups in GS/OS dialogs need the same slow press (mousedown, sleep about 0.15 s, mouseup). A fast `xdotool click` did not register. Print dialog fields reset each time it opens.
- FileWriter in the sandbox (Hermes):
  - Open Hermes from the bottom item of the Apple menu. Type text first, or Print... does nothing.
  - Print... is in the document's own File menu (about 84,96), not the desktop File menu (greyed out).
  - Enable FileWriter in the serial config: Ctrl+F1, then Serial Port Configuration, so the printer slot is 4. Use Slot 1 (port 0, `g_serial_cfg[0] = 4`). Slot 2 (`g_serial_cfg[1]`) receives nothing from Hermes.
  - Control Panel > DC Printer: Port = Printer, Type = ImageWriter.
  - Quit with Special > Shut Down (press-and-hold). At "Save changes?", choose Discard.
  - SIGTERM flushes a buffered page normally (SDL turns SIGTERM into a quit event).
  - Mouse input needs a keypress first to focus the guest.
- Hand-written 65816 programs: keep code and data out of `$0400–$07FF` (the text page). Load them through the monitor, run with `300G`, and end with `jmp $ff69` to return to the monitor.
- gdb batch pattern: `timeout 120 gdb -batch -x script.gdb --args /root/build-dbg/iigs-emu -cfg x.cfg`. End scripts with `kill` so the emulator exits. `$fp` is a built-in register alias, so use other names for convenience variables. Calling emulator functions while stopped works, for example `call dynapro_handle_write_file($dskp, $fileh)`. This exercises real code paths without guest I/O.

### Test programs and tools

- `claude/harness/`: hand-written 65816 programs. Assemble with `64tass -b -o out.bin file.asm` (raw bytes at `$0300`), then load and run them as in the harness gotchas above. Each header describes its inputs and results.
  - `scrap-test9.asm`: host clipboard accumulation. Set the guest text at `$00:6000` and `$00:6008` first. After a correct ZeroScrap the host clipboard reads `BBBB`.
  - `kbd-skip-test.asm`: counts keystroke skips. Results are at `$1000–$103D`. Paste 62 characters and compare. Use `boot-28.cfg` for a slow guest.
- `claude/tools/`:
  - `mkhex.py BIN START`: prints a binary as monitor hex lines (`ADDR: XX ...`, CR-separated). START is hex.
  - `prodos_tool.py IMAGE CMD`: reads ProDOS `.po`/`.hdv` images. Commands: `ls`, `get NAME OUTFILE`, `find PATTERN`, `tools NAME...`, and the Toolbox-call scans `scan`, `scrap`, `le`.
  - `fuzz/run.sh [SECONDS] [WORKDIR]`: coverage-guided fuzzing of the disk image readers (GCC `trace-pc`, ASan/UBSan). `seeds.py` makes the starting images. Usage and replay are in the script header.

## Open Items (Bugs/Decisions go here)

- Toolbox hook: the `$E1000x` user dispatch vectors (`$E10008`, `$E1000C`) are not covered. Static scans show them in MAZER.II, but whether they carry Scrap calls is unverified.
- TEXT scrap encoding is not stated in any Toolbox reference (Vol. 2 pp.341–357, and none mention Mac Roman). The Mac Roman reading rests on the GS/OS Reference's extended-ASCII note and on Copy bytes seen at runtime (`$8E` for é).
- Other GS/OS apps' Copy and Paste are untested.
- ZIP64 central directory (`undeflate_zipfile_make_list`): by reading, the extra field's compressed and uncompressed sizes are taken in the reverse of the ZIP spec's order. Not reproduced.
- A leading `# ` was lost once in an 8 MHz keystroke paste. Not reproduced.
- Config panel keys: the disk picker's Z (DynaPro) and A (mount all) read keys from the ADB panel queue (`adb.c:1844`), which uses the emulator's key-code table. A user remap of `z` or `a` in `input.map` changes what the picker sees. The user wants menu input routed through SDL instead. Not started, and the approach is not agreed.

## How to work on it

- GUI testing is typically required during development so xorg and wayland (sway) should be available, pipewire is the preferred sound system.
- Ensure background tasks are closed cleanly after serving their purpose rather than being left in a hung state to ensure sandbox stability.
- Projects must build free of warnings using (-Wall -Wextra -Wshadow -Wduplicated-cond -Wduplicated-branches -Wlogical-op -fanalyzer, ASan/UBSan and undefined behavior checks/fuzzing), this includes vendored code.
- Extra warning checks are handled on a case by case basis due to noise (-Wformat=2 -Wnull-dereference -Wold-style-cast -Wuseless-cast -Wconversion, memory leak checks)
- Projects should be built with -O0 at first and then ultimately -O2 since it reveals more warnings, we also release using -O2.
- Any external dependencies a project needs should always be the latest release versions, inform the user if the project has become outdated so appropriate fixes can be made.