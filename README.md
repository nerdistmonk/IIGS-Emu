# IIGS-Emu

An Apple II Family Emulator derived from GSPlus/KEGS lineage.

- Credit to Dagen for his SDL3 port of GSPlus.
- Credit to Kent Dickey for KEGS.
- Credit to Fredric Devernay for his contributions to the debugger.
- IIGS-Emu design by R.Shaklfrd (nerdistmonk).
- IIGS-Emu programming by Claude Haiku.

Note: Claude is my development partner in all of my projects, acting as the
team's programmer while I act as the team's designer, project lead and Q/A.
I care immensely about the quality of my workmanship and do not ship broken
slop, the stuff I make is stuff I use on my own workstation.

My main project thread can be found on the garden, all my active projects are on in the first post:
https://macintoshgarden.org/forum/basilisk68k-modernized-variant-of-basilisk-ii-64bit-linux

## Requires Apple IIGS ROM (Not Included)

**Which ROM:** the IIgs shipped with two ROM versions. **ROM 03** (256 KB, the
later model) is the usual choice; **ROM 01** (128 KB) is also fully supported.
IIGS-Emu does **not** support the early ROM 0 or the unreleased ROM 04 prototype.

**Where to put it:** name the file `ROM`, `ROM.01`, or `ROM.03` and place it in
your home directory, next to the app, or next to your `config.kegs`. IIGS-Emu picks
it up automatically. You can also select one at runtime: press **Ctrl+F1 → ROM File
Selection → ROM File** and browse to it. A handful of other common names
(`APPLE2GS.ROM`, `APPLE2GS.ROM2`, `xgs.rom`, `342-0077-b`, …) are recognized too.

**Did it work?** A valid ROM 01 file is exactly **128 KB** and a ROM 03 is **256
KB**. If IIGS-Emu boots to the "Check startup device" screen, the ROM loaded fine —
it just needs a disk. Press **Ctrl+F1** to mount a disk image, or drag one onto the
window.

### Features Unique to IIGS-Emu:

- **Rewritten Input System with Gamepad support** - SDL3 Support for the IIgs joystick.
  Buttons and sticks can be rebound under Remap Controls, and any key can be
  bound to a joystick button or paddle there. Uses the controllerdb.txt to
  support a wide range of gamepads.

- **Zoom** - Ctrl+1 zooms in and Ctrl+2 zooms out, 100-200% in 1% steps. It
  magnifies the final processed image around the centre, so filters and CRT
  still apply. The level is saved as `zoom` in config.kegs. Both keys are
  rebindable under Remap Controls > Mouse and Actions.

- **On-screen display** - a short message in the top-right corner when a hotkey
  changes something (zoom, speed, fast disk, scanlines, CRT, mouse capture,
  screenshots, and so on). It stays for 2 seconds and does not scale with zoom.
  Turn it off with **Show OSD** under Ctrl+F1 > System Configuration (on by
  default, saved
  as `g_osd_enable` in config.kegs).
  
- **xBRZ 2x filter** - `-xbrz 1` or the Display Effects menu (Ctrl+F1). Doubles the
  picture with a corner-smoothing filter and doubles the window size; CRT
  effects apply on top of it.
  - **Tip: reduce vertical lines** - the IIgs' colour stripes on solid areas
    like the desktop wallpaper can look like vertical lines. Set Horizontal
    Blur to about 70 (`-hblur 70`, or Ctrl+F1 > Display Effects > Horizontal Blur)
    to smooth them out. It is a little softer; lower values keep more detail.
    
- **Host clipboard** - Ctrl+Shift+C copies the text screen (text modes only) to the
  host clipboard. MouseText cells (alternate character set on) copy as `?`.
  Ctrl+Shift+V types the host clipboard into the IIgs as keystrokes, paced so slow
  programs keep up, and starts once Ctrl and Shift are released. Each non-ASCII
  character types as one `?`. GS/OS Edit>Copy and Edit>Paste share the same host
  clipboard (tested with Hermes) and convert accented letters between Mac Roman and
  UTF-8. Host characters with no Mac Roman form, such as €, paste as `?`. Both
  hotkeys can be rebound under Remap Controls > Mouse and Actions.
  
- **FileWriter virtual printer** - set a serial port's Main setting to
  `FileWriter printer` under Serial Port Configuration (Ctrl+F1). The printer
  emulates an Apple ImageWriter II with support for color output. Each
  page is saved as a pixel-faithful `.png` in the Screenshot Directory (`ssdir`),
  or the config.kegs folder if unset. A page with any colored ink is saved in
  RGB. A page with ASCII text also gets a text-only `.txt` (Mac Roman, CR line
  endings). Pages are written at form feed, when the paper runs past the page
  length, when the port is changed, at normal quit, and at emulator exit.

- Intentionally not supported by FileWriter:
  ESC v, software select, true proportional spacing, paper-out, and perforation
  skip. Not emulated: high-ASCII MouseText (ESC Z) and a real NLQ font.
  Sub/superscript (ESC x, ESC y, ESC z) squashes each 9-row glyph into 5 rows, so
  it is a rough approximation. MyWord has no color support, so its Color job
  prints black.

- **Supports Apple II Software and the Mockingboard** - Mockingboard can be toggled
  in the config menu, or the emulator can be started in Apple 2 mode with the -a2
  argument (use -gs to start in GS mode, the config file remembers whatever mode you
  were in last).
  
- **CMake build** - a single SDL3 app built with CMake, with prebuilt
  GNU/Linux downloads.

### Features:

- **Window & display options** - `-fullscreen`, `-borderless`, `-noaspect`,
  `-highdpi`, `-nohwaccel`, plus window position.
  
- **Screenshot capture** - writes the framebuffer to disk. Ctrl+F5 by default; rebind
  under Remap Controls. Files go to the Screenshot Directory (`ssdir`), or the config.kegs folder if unset.
  
- **Terminal debugger** - a REPL for the built-in 65816 debugger from the
  controlling terminal.
  
- **Drag-and-drop disk loading** - drop a disk image on the window and IIGS-Emu
  picks the slot from the WOZ disk type or the file size.
  
- **Centered 8-bit video modes** - 40/80-column text, GR, HGR and DHGR are
  560 pixels wide vs. super-hires' 640; IIGS-Emu centers them instead of
  GSplus's left-align. `-centera2 0` (or the Display Effects menu) restores
  the GSplus behavior.
  
- **CRT scanline simulator** - `-scanline <0-100>`. Bind the scanlines action under Remap Controls to toggle it.
- **Curved CRT effect** - `-crt 1` with `-crtcurve` / `-crtmask` / `-crtglow`
  / `-crtvignette`. Bind the crt action under Remap Controls to toggle it. Screen curvature, RGB phosphor mask,
  bloom, and vignette; composes with the scanline simulator.
  
- **Speed control** - Ctrl+F3 cycles Unlimited, 1.024 MHz, 2.8 MHz, and ZipGS
  Accelerator (the default). ZipGS Accelerator runs at the clock set by
  **ZipGS Speed** (8, 16, 32, 64, or 128 MHz, default 8) under Ctrl+F1 >
  System Configuration,
  but only while software has enabled the ZipGS card. Otherwise that clock is not used.

## Controls

By default the Apple IIgs gets the keyboard directly, F1–F12 included. The emulator
reserves only these host keys:

| Key | Action |
|---|---|
| **Ctrl + F1** | Open or close the configuration menu (mount disks, pick a ROM, settings) |
| **Ctrl + F2** or **middle-click** | Grab / release the mouse (confines the pointer to the window) |
| **Ctrl + F12** | Reset the IIgs |
| **Ctrl + 1** / **Ctrl + 2** | Zoom in / zoom out |
| **Ctrl + F3** | Cycle speed (Unlimited, 1.024 MHz, 2.8 MHz, ZipGS Accelerator) |
| **Ctrl + F4** | Toggle fast disk emulation |
| **Ctrl + F5** | Save a screenshot |
| **Ctrl + Shift + C** | Copy the text screen to the host clipboard (text modes only) |
| **Ctrl + Shift + V** | Type the host clipboard into the IIgs as keystrokes |

The IIgs keys are named by their Apple II-era names, which map to the modern
keys: **Open Apple** is **Command** (either side, the "clover" key), and
**Closed Apple** is **Option** (either side). The Remap Controls menu lists them
as Command and Option. On a PC keyboard, **Command is the Windows (Super) key**
and **Option is Alt**.

There are two ways to copy and paste, and both use your computer's clipboard:

| Keys | Use it for |
|---|---|
| **Windows + C** / **Windows + V** | Edit > Copy and Paste inside GS/OS applications |
| **Ctrl + Shift + C** / **Ctrl + Shift + V** | BASIC and text screens: copy the screen, or type the clipboard in |

Your desktop may claim some Windows-key shortcuts for itself. If so, use the
application's Edit menu with the mouse.

F1–F15 and the six navigation keys (Help/Insert, Home, Page Up, Forward Delete,
End, Page Down) reach the IIgs as extended keyboard keys. They type no character
and do not hold Open Apple.

Other emulator actions (status line, debugger go, fullscreen, CRT effects,
scanlines, and warp pointer) have no default key. Bind them
under **Control Configuration > Remap Controls > Mouse and Actions**.

While the config menu is open, the IIgs receives no keyboard or mouse input.
The menus read your keyboard directly, so Remap Controls bindings do not change
their keys, and a controller cannot move around them. The Config Panel binding
still opens and closes the menu, and the mouse wheel still scrolls.
By default, Caps Lock latches the IIgs Caps Lock key; the host Caps Lock light
does not show that state.

Only the US keyboard layout is supported. The emulator always reports layout 0
and character set 0, and it ignores a layout chosen in the Control Panel, so
non-US layouts do not change which characters keys produce. Option accent keys
work in GS/OS applications: Option+E, Option+U, and Option+N are dead keys (Option+E
then e gives é), and Option+C gives ç directly. Holding Option+E past the
emulator's key repeat delay (about 0.75 seconds by default) repeats the E, which
can leave extra bare accents (´´´´e).

In Remap Controls, **Return** replaces what a row is bound to, **A** adds another
key, button or stick alongside it, and **X** clears the row. With two sticks on
one paddle, the one pushed furthest wins.

The mouse wheel sends Up and Down arrows by default, one keystroke per notch.
To change that, select a row under **Remap Controls > Editing and Arrows** and
scroll the wheel, the same way a mouse button is captured. In `input.map` the
sources are `wheel:UP` and `wheel:DOWN`.

You can also **drag & drop** a disk image onto the window to mount it. WOZ images
go to slot 6 (5.25") or slot 5 (3.5") from their disk type; other images are
placed by file size.

### Disk picker

Open **Ctrl+F1 > Disk Configuration**, select a drive, and press Return to browse
for an image. Keys inside the picker:

| Key | Action |
|---|---|
| **Up / Down**, **Page Up / Page Down** | Move through the list |
| **Return** | Open a folder, or mount the highlighted image |
| **Tab** | Edit the path |
| **Z** | Mount the browsed folder as a DynaPro volume in the selected drive. Files saved to the volume appear in the folder. |
| **A** | On an image with several partitions, mount each partition from the cursor down, filling consecutive drives in that slot |
| **Esc** | Eject the drive (if one is loaded) and close the picker |
| **Other letters** | In the file list, jump to the first file starting with that letter |

Keys with Command or Ctrl do not reach the picker, so its shortcuts are plain keys.

## Command-line options

Run `build/iigs-emu --help` for the full list. The common ones:

- `-a2` - Apple II preset: 1.0 MHz, 0 MB expansion RAM, Mockingboard on.
- `-gs` - IIgs preset: ZipGS 8 MHz, 8 MB expansion RAM, Mockingboard off.
- `-mem <bytes>` - expansion RAM size. It is applied last, so it overrides `-a2`,
  `-gs`, and the value saved in config.kegs.
- `-s<slot>d<drive> <file>` - insert a disk at startup, for example `-s5d1 game.po`.
- `-cfg <file>` - use another config file (created if missing). The working directory
  changes to that file's folder.
- `-map <file>` - use another input map (default: `input.map` beside config.kegs).
- `-<name> <value>` - set any other config variable, for example `-scanline 40`.

The Mockingboard in Slot 4 setting under Ctrl+F1 > System Configuration applies
on reset. `-a2` and
`-gs` set it at startup.

## Building from source

IIGS-Emu builds with CMake. SDL3 is used if installed, otherwise built from source
automatically. From the repository root:

```sh
cmake -B build -S src
cmake --build build --target iigs-emu
```

This produces the `build/iigs-emu` executable. CMake uses its default generator
(Unix Makefiles on Linux).

For a release, run `sh build_release`. It builds with `-O2` into `release/`,
which holds only the files to ship. It **deletes `release/` first**, so don't
keep settings or disk images there.

### Dependencies

You need a C compiler (GCC), CMake, Make, and git.
SDL3 is used if installed;
otherwise it is built from source, which needs development headers for your
system's display and audio stacks:

- **X11 or Wayland:** the X11 extension libraries (Xext, Xrandr, Xcursor, Xi,
  Xfixes, Xss, Xtst, Xinerama), Wayland client and protocol files, libdecor, and
  xkbcommon.
- **Graphics:** DRM, GBM, EGL, and OpenGL/GLES.
- **Audio:** PulseAudio, ALSA, PipeWire, and sndio.
- **Other:** D-Bus, udev, and IBus.

Package names vary by distribution. Search your package manager for the matching
`-dev` or `-devel` packages.
