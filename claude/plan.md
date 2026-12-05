# plan

This file lists open items only. Finished work is in `completed.md`.

## Status

- Clipboard bridge, FileWriter printer and the config panel picker keys are finished. See `completed.md`.
- Open work is the list under "Open items" and "Planned work".
- Architecture and build are in `claude/CLAUDE.md`.

## Resume

- Read this file first, then `completed.md` for decisions already made.
- Run `git log --oneline -10` for the current repo state.
- Sandbox: Xorg `:1` may still be running from an earlier session. Start displays with `/root/iigs-env/start-displays.sh` (it skips Xorg if `:1` is up) and stop them with `/root/iigs-env/stop-displays.sh`. Test scripts and PNG compare tools are in `/root/iigs-test/work`, outside the repo.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open items

- Toolbox hook: the `$E1000x` user dispatch vectors (`$E10008`, `$E1000C`) are not covered. Static scans show them in MAZER.II, but whether they carry Scrap calls is unverified.
- TEXT scrap encoding is not stated in any Toolbox reference (Vol. 2 pp.341–357, and none mention Mac Roman). The Mac Roman reading rests on the GS/OS Reference's extended-ASCII note and on Copy bytes seen at runtime (`$8E` for é).
- Other GS/OS apps' Copy and Paste are untested.
- A leading `# ` was lost once in an 8 MHz keystroke paste. Not reproduced.

## Inherited items

None.

## Planned work

- Config panel keys: the disk picker's Z (DynaPro) and A (mount all) read keys from the ADB panel queue (`adb.c:1844`), which uses the emulator's key-code table. A user remap of `z` or `a` in `input.map` changes what the picker sees. The user wants menu input routed through SDL instead. Not started, and the approach is not agreed.

## Working rules

These come from the user's instructions. Follow them in every session.

- Ask before any behaviour change, one question at a time, in the reply text. Do not use `ask_user`: the user cannot see text written before its prompt.
- Answer discussion questions in plain prose. Explain things in plain terms; the user is not a programmer.
- Before blaming a cause for a user-reported bug, confirm the settings the user actually uses. Do not assume defaults.
- Stop promptly when told, and do not keep working on topics the user has dropped.
- Do not delegate work to sub-agents. Do the work directly.
- Toolchain: GCC and CMake only. No Clang tooling (clang-format, clang-tidy).
- Platform: Linux only. Do not add macOS or Windows code paths.
- Do not add features the user did not request. State assumptions. If a design detail is unclear, ask. Avoid hardcoded control assignments in remapping features.
- Confirm each bug at runtime (ASan/UBSan or gdb) before changing code.
- Commit and push only on explicit instruction. Use `git -c user.name=nerdistmonk -c user.email=5949983+nerdistmonk@users.noreply.github.com`. Add the trailer `Co-authored-by: copilot-swe-agent[bot] <198982749+Copilot@users.noreply.github.com>`. Write a short imperative subject and a body that explains why.
- Close background processes cleanly. Stop processes by literal PID. Do not use `pkill`, `killall` or `kill $VAR`.
- Complete work should be moved from the plan.md to a file called completed.md. The decisions recorded in `completed.md` are the user's. Do not reverse them without asking.
- Code must build cleanly and free of warnings (-Wall -Wextra -Wshadow -Wduplicated-cond -Wduplicated-branches -Wlogical-op -fanalyzer, sanitizers and such)
- Comment code only where it needs clarification. Keep replies concise (100 words or fewer unless the task needs more).
- Check outside advice against the code and the uploaded docs before adopting it. Some of it has been wrong.
- Do not create planning or notes markdown in the repo, except this `claude/` folder when asked.

## Environment

- No Docker; the user asked for that.
- Compiler: GCC 16.2.0 is the reference. If it is missing, build it (see Building GCC 16.2.0).
- SDL3 3.4.20 is built from the GitHub release tarball (it needed `libxtst-dev` and the X11, Wayland, ALSA and PipeWire dev packages).
- A normal build runs against the system libstdc++: it needs `GLIBCXX_3.4.31`, and the system library has up to 3.4.33. Sanitizer builds need GCC 16's `libasan` and `libubsan`.
- Start the displays with `/root/iigs-env/start-displays.sh` before any run: Xorg (dummy driver) on `:1` and headless sway on `wayland-1`.
- PipeWire and WirePlumber are installed. sway, grim, wlrctl and ImageMagick are not: `apt-get install sway grim wlrctl imagemagick` before GUI or screenshot work.
- Screenshot: X11 `import -window root -display :1 <file>`. Headless sway: `grim -o HEADLESS-1 <file>`. `swaymsg seat seat0 cursor` does not give the seat a pointer (`swaymsg -t get_seats` shows `capabilities: 0`), so clicks need a `zwlr_virtual_pointer_v1` client. `wlrctl pointer` moves are relative, and its virtual pointer lasts only as long as its process.
- The sandbox has no ALSA device.
- Full GUI testing needs Xorg and Wayland (sway). PipeWire is the preferred sound system. Xorg `:1` is used for boot tests. Headless sway works for Wayland runs.
- Sandbox results are not the user's results. The user tests on another machine with their own build.

## Building GCC 16.2.0

First check whether it is already there, If it is, skip this section.

The user uploads the source as `gcc-16.2.0.tar.7z`. It is a cut-down tree, not the upstream release. Missing: `gcc/testsuite` (including `selftests`), `libstdc++-v3/testsuite`, `gcc/ada`, the bundled gmp, mpfr, mpc and isl, and `gcc/version.cc`. A plain `configure && make && make install` fails in three places. The recipe below works around each one. No compiler source is changed.

1. Host packages: `apt-get install g++-14 cmake p7zip-full bison libgmp-dev libmpfr-dev libmpc-dev libisl-dev`. The system GMP, MPFR, MPC and ISL replace the missing bundled copies.
2. Extract to `/root/gcc16`: `7z x gcc-16.2.0.tar.7z -so | tar -x -C /root/gcc16`. The tree is `/root/gcc16/gcc-16.2.0`.
3. Add two stubs for the missing test suites, before configuring:
   - `mkdir -p /root/gcc16/gcc-16.2.0/gcc/testsuite/selftests`. Without it, the build stops with `No rule to make target '.../gcc/testsuite/selftests', needed by 's-selftest-c'`.
   - Create `/root/gcc16/gcc-16.2.0/libstdc++-v3/testsuite/Makefile.in` with a tab before `@true`:
     ```
     # Stub: the libstdc++ testsuite is missing from this source tree.
     .DEFAULT:
     	@true
     ```
     Without it, libstdc++'s configure aborts, `libtool` is never generated, and the build fails later. If that already happened, delete `build/x86_64-pc-linux-gnu/libstdc++-v3` and rerun make.
4. Configure out of tree, with the host GCC 14:
   ```
   mkdir /root/gcc16/build && cd /root/gcc16/build
   CC=gcc-14 CXX=g++-14 ../gcc-16.2.0/configure --prefix=/opt/gcc-16.2.0 \
     --enable-languages=c,c++ --enable-libsanitizer --disable-multilib \
     --disable-bootstrap --disable-nls --disable-libgomp --disable-libitm \
     --disable-libvtv --disable-libssp --disable-libquadmath
   ```
   The user asked for C, C++ and the sanitizers only. `--disable-bootstrap` skips the three-stage build.
5. Build only the needed targets. A plain `make` also builds `libada`, which fails because `gcc/ada` is missing:
   ```
   make -j$(nproc) all-gcc all-target-libgcc all-target-libbacktrace \
     all-target-libatomic all-target-libstdc++-v3 all-target-libsanitizer
   ```
6. Install the same subset:
   ```
   make install-gcc install-target-libgcc install-target-libbacktrace \
     install-target-libatomic install-target-libstdc++-v3 install-target-libsanitizer
   ```
7. Check: `/opt/gcc-16.2.0/bin/gcc -v` prints the configure line above. Compile a small heap overflow with `-fsanitize=address` and confirm ASan reports it.
8. Delete `/root/gcc16/build` afterwards. It is about 4.3 GB, and the disk has filled up before. The install is about 1.9 GB.

## Repo notes

### Project

- IIgs-Emu: Apple IIgs emulator forked from KEGS/GSplus, SDL3 build.
- Repo: `/root/IIGS-Emu`, remote `origin` = `nerdistmonk/IIGS-Emu`, branch `main`.
- Build and configure: see `claude/CLAUDE.md`.

### Setup and run

The scripts use absolute paths: `/root/iigs-env`, `/root/iigs-test`, and `/root/IIGS-Emu/build/iigs-emu`.

1. Install packages. Ubuntu 24.04 has no SDL3 package, so CMake fetches SDL3 `release-3.4.10` from GitHub (needs network). `xserver-xorg-input-void` is not in 24.04:
   ```
   apt-get install -y cmake git build-essential p7zip-full xdotool xclip imagemagick xserver-xorg-core xserver-xorg-video-dummy xauth x11-utils sway python3-venv 64tass libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev libxinerama-dev libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev libdrm-dev libgbm-dev libegl-dev libgl-dev libgles-dev libpulse-dev libasound2-dev libpipewire-0.3-dev libsndio-dev libdbus-1-dev libudev-dev libibus-1.0-dev
   ```
2. Extract the uploaded assets. ROMs, disk images, and reference docs are not in the repo. The upload folder is `/root/.copilot/uploads/<session>/`, and its name and archive names change between sessions. Find the folder with `ls -d /root/.copilot/uploads/*/`, list it, and extract each file into `/root/iigs-assets/`:
   - `.tar.bz2`: `tar -xjf <file> -C /root/iigs-assets`
   - `.7z`: `7z x <file> -o/root/iigs-assets`
   - Disk images (`.hdv`, `.po`, `.2mg`): copy into `/root/iigs-assets/`
3. Copy the scripts, make them executable, and create the venv that `fakepad.py` needs:
   ```
   mkdir -p /root/iigs-env /root/iigs-test/work
   cp /root/IIGS-Emu/claude/env/* /root/iigs-env/
   chmod +x /root/iigs-env/*.sh /root/iigs-env/fakepad.py
   python3 -m venv /root/iigs-env/venv && /root/iigs-env/venv/bin/pip install evdev
   cp /root/IIGS-Emu/claude/configs/*.cfg /root/iigs-test/work/
   ```
4. Provide the ROM. Loading a config changes the working directory to `/root/iigs-test/work`, so the link goes there, not in `/root/iigs-test`. ROM 3 is the image that boots (see `claude/CLAUDE.md`, Runtime Requirements). In the current extraction it is `ROM03.ROM` (262144 bytes):
   ```
   ln -sfn "/root/iigs-assets/Apple IIGS Software/ROM03.ROM" /root/iigs-test/work/ROM.03
   ```
5. Build: see `claude/CLAUDE.md`, Build Commands.

Run:
```
/root/iigs-env/start-displays.sh                 # Xorg :1 and headless sway wayland-1
/root/iigs-env/run-emu.sh x11 -cfg /root/iigs-test/work/boot-nodisk.cfg
/root/iigs-env/stop-displays.sh
```

- Smoke test: the log shows `Found ROM at path: ROM.03`, and the screen shows "Check startup device!" with the Applesoft `]` prompt.
- Stderr is noisy with `GRIND` debug lines. Filter with `grep -a -v GRIND`. ALSA and XDG_RUNTIME_DIR warnings are environmental.
- `start-displays.sh` skips starting Xorg if `/tmp/.X11-unix/X1` exists. If Xorg won't start because of a stale socket, remove `/tmp/.X11-unix/X1` and `/tmp/.X1-lock`, then rerun it.
- Configs (`claude/configs/`, copied in step 3):
  - `boot-nodisk.cfg`: boots to `]` with no disks.
  - `boot-sys604.cfg`: `boot-nodisk.cfg` with `s7d1 = /root/iigs-assets/System6_and_Games/System 604.hdv`. Use it for Hermes and clipboard tests.
  - `boot-28.cfg`: `boot-sys604.cfg` plus `g_limit_speed = 2` (2.8 MHz).
- The emulator rewrites the `bramN[xx]` lines on config save (`clk_write_bram()`, called from `config.c:2049`). So the work copies in `/root/iigs-test/work` drift from `claude/configs/`. Copy the repo versions again for a clean baseline.
- Gamepads: `/root/iigs-env/fakepad.py xbox360|snes` creates a uinput pad and reads commands from `/root/iigs-env/pad.fifo`. It needs root.

Checking state:

- `. /root/iigs-env/env.sh` (copy in `claude/env/env.sh`) sets `DISPLAY=:1`, `WAYLAND_DISPLAY`, `XDG_RUNTIME_DIR`, and dummy audio for ad-hoc commands.
- `/root/iigs-test/work/input.map` is the live input map used by the test configs. It is not committed. Remap Controls rewrites it.
- The window id changes each launch: `DISPLAY=:1 xdotool search --name IIGS-Emu`. Find the PID with `ps -eo pid,args | grep iigs-emu`.
- Screenshot: `DISPLAY=:1 import -window <id> file.png`, then view it.
- Boots to the Applesoft `]` prompt with no disk. Read registers with `PRINT PEEK(-16347)` ($C025), `PEEK(-16287)` ($C061), `PEEK(-16384)` ($C000).
- Hold a key during Return: `xdotool keydown F7; xdotool key Return; xdotool keyup F7`.
- Baseline `$C025` with no keys held is 32 (latch bit) or 0.
- Host clipboard: `DISPLAY=:1 xclip -selection clipboard -o` reads it, and `xclip -selection clipboard` writes it.
- Display check: `xdpyinfo -display :1`.

### Test harness gotchas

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

### Test fixtures

- `/root/iigs-assets/System6_and_Games/System 604.hdv` (the image `boot-sys604.cfg` mounts) contains ShrinkIt as `/ARCHIVE.UTILS/GS.SHRINKIT` (type $B3, aux $DB07).
- `GS.Diag.v2.1.SDK` and `GSMEMTESTv20.SDK` are NuFX archives, not AppleSingle. They are not in the current `/root/iigs-assets` extraction, so find them in the uploads before use.
- ShrinkIt creates AppleSingle through the Special menu, "Create AppleSingle...". Drag from Special to the item (mousedown, mouseup). The File menu has no AppleSingle option.
- The desktop wallpaper, drawn by DeskMaker, contains fake disk-like icons. Trust only real volume icons and window contents.

### Test programs and tools

- `claude/harness/`: hand-written 65816 programs. Assemble with `64tass -b -o out.bin file.asm` (raw bytes at `$0300`), then load and run them as in the harness gotchas above. Each header describes its inputs and results.
  - `scrap-test9.asm`: host clipboard accumulation. Set the guest text at `$00:6000` and `$00:6008` first. After a correct ZeroScrap the host clipboard reads `BBBB`.
  - `kbd-skip-test.asm`: counts keystroke skips. Results are at `$1000–$103D`. Paste 62 characters and compare. Use `boot-28.cfg` for a slow guest.
- `claude/tools/`:
  - `mkhex.py BIN START`: prints a binary as monitor hex lines (`ADDR: XX ...`, CR-separated). START is hex.
  - `prodos_tool.py IMAGE CMD`: reads ProDOS `.po`/`.hdv` images. Commands: `ls`, `get NAME OUTFILE`, `find PATTERN`, `tools NAME...`, and the Toolbox-call scans `scan`, `scrap`, `le`.

### Reference docs

- Reference docs are copyrighted and are not in the repo. The uploaded PDFs have OCR text layers, and text copies are under `/root/iigs-assets/Reference_Materials/`:
  - `Reference Docs - Hardware/`: hardware references, the ADB spec, the ImageWriter II manual, and others.
  - `Reference Docs - Software/`: Toolbox Reference Vol. 1, 2, and 3, the GS/OS Reference, the Firmware Reference, and others.
  - `AppleTechNotes/`.
- If a new PDF needs text, extract it with pypdf in its own venv, not system pip (`python3 -m venv /root/pdf-venv && /root/pdf-venv/bin/pip install pypdf`).
