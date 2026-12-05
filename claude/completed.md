# completed

Finished or dropped work. The decisions here are the user's. Do not reverse them without asking. Open work is in `plan.md`.

## Dropped or accepted by the user

- Right-mouse bind discussion: dropped. Do not raise it again.
- AppleWorks GS Edit>Copy and Edit>Paste make no Scrap Manager calls on any `$E1` entry, so the clipboard bridge does not cover them. Out of scope by decision.
- FileWriter idle save does not cover continuous printing. With no 1 s gap between bytes, a crash or SIGKILL still loses the page. The user chose not to add a periodic save.
- FileWriter ESC c has no direct test on the user's build. Accepted: WordPerfect sends ESC c at job start and mid-job, so the user's WordPerfect prints exercise it.
- MyWord prints black. Its Color job sends only `ESC K 0` (72 commands, all digit 0), so this is not a FileWriter bug. Paint256 Color prints RGB after the `IW10C` reply.
- SHR blocks text-page copy.
- ESC c (soft reset) leaves the 8th bit Included (the manual says Ignore).
- ESC m n reads one digit and ignores it (it also turns NLQ off, as ESC a 0 does). The user chose this over the manual, which conflicts on ESC m.
- ESC ? reports no sheet-feeder flag.
- High-ASCII MouseText (ESC Z) is not implemented.
- After FF, a page-carry sits at the top, so text printed right after FF overlaps it. The user chose to keep this.

## Config panel (commit `4ad843a`)

- Z mounts the browsed folder as a DynaPro volume and A mounts all partitions of an image, both in the disk picker. The `-a2`/`-gs` presets and `-mem` precedence are in `src/sim65816.c` and `src/config.c`. README documents the picker keys and command-line options. Command and Ctrl combinations never reach the picker (`adb.c:1844`).

## Clipboard bridge

- Handles ASCII and Mac Roman text (`clipboard.c`). Design is in `claude/CLAUDE.md`, Clipboard.
- Ctrl+Shift+V types one `?` per non-ASCII character, and waits for Ctrl and Shift to be released first.
- Copy and paste are verified in WordPerfect, Hermes, and System 6.

### Verified (emulator only, not hardware)

- Clipboard: Edit>Copy and Edit>Paste work in WordPerfect (user test), Hermes, and System 6.0.4. Multi-line copy from Hermes works (user test). Two host lines pasted into Hermes stay intact.
- Copy of separate lines: Edit>Copy of line 1, then line 2, leaves only line 2 on the host clipboard (ZeroScrap clears).
- Non-ASCII: Hermes Option dead keys give é ä ñ ç. Copy writes UTF-8 (C3 A9, C3 A4, C3 B1, C3 A7), and paste renders them. Host `xé€ü` pastes as `x???`.
- Paste waits for Ctrl and Shift to be released. Before this fix, host `abc` gave only `c`. Now `abc` types in full with Ctrl+Shift held 2.5 s after V.
- Text-page copy with the alternate charset on: codes `$40 $41 $C1 $61 $21` copy as `??Aa!`. With it off, `@AAa!`.
- Copy modes: TEXT copies all 24 rows, MIX the bottom four. SHR blocks copy (user decision).
- Keystroke paste into Hermes at 2.8 MHz: 580/580 characters matched with pacing (`PASTE_FRAMES_PER_KEY`).
- Keys: F1 held gives `$C061`=0, `$C025`=16, and no character. Nav keys give no character and set `$C025` bit 0x10 while held. Remap F7 → adb:0x73 (Home) gives `$C025`=48 while held, with no stray character. Releasing Shift and F1 in either order leaves `$C025` clear. The config panel ignores F-keys and nav keys.
- Mouse wheel (xdotool click 4/5): each notch sends one press/release of 0x3e (Up) or 0x3d (Down). A Remap-UI rebind of wheel Up to Right persists after the panel closes.
- PutScrap appends to the host clipboard unless ZeroScrap runs first (Toolbox Reference Vol. 2, p.346). The bridge matches it.
- Toolbox hook: PutScrap (135-byte table) and GetScrapSize (7 for `Héllo ü`, 6 for `Café ñ`) work through `JSL $E10004` and `JML $E10000`.
- Harness programs (hand-written 65816): text copy and paste, PutScrap CR→LF with high-bit mask, append, and hotkey isolation.
- FileWriter, user's build: Hermes Print produces a page, and WordPerfect prints correctly. A WordPerfect job followed by a Print Shop job starts a new sheet. Sandbox results are under FileWriter.

## FileWriter virtual printer

The user's build prints correctly from Hermes and WordPerfect. Verification is ASan/UBSan and harness runs in the sandbox, not on hardware.

- Code: `src/filewriter.c`, `src/filewriter_font.h`, and `write_png_gray1()` in `src/png_write.c`. Serial config value 4 selects FileWriter in both serial menus (`config.c`). Overview is in `claude/CLAUDE.md`, Input.
- Output per page: a `.png` (pixel-faithful; 1-bit greyscale for black-only pages, RGB when any color ribbon printed) and a `.txt` (Mac Roman, CR line endings; `filewriter.c:12`). The `.txt` is written only if the page has ASCII text. Bitmap-only pages (ESC S/G, such as Hermes) get only the `.png`. The canvas is 1360×1584 px (8.5×11 in at 160×144 dpi). The 8th bit is included by default.
- Flush: FF, page end, port close, normal quit (`filewriter_flush_all()`, `sdl_driver.c`), and any `exit()` (`fw_atexit`, `filewriter.c`).
- Idle save: after `FW_IDLE_FRAMES` (60, about 1 s) with no byte, the in-progress page is saved under a stable stem (`fw_write_page`). Later saves overwrite the same files.
- Job end: after `FW_JOB_END_FRAMES` (300, about 5 s) with no byte, the sheet is flushed and the next job starts on a fresh sheet at the top and left margin (`fw_end_job`). A pause over 5 s mid-job also starts a new sheet.
- Implemented: printable text, CR, LF, FF, BS, and CTRL-_ n feed. ESC pitch (n N E e q Q p P; proportional uses 8-dot cells). ESC T L F H D Z R G S g V A B f r c l. ESC l 0 turns CR insertion on (default), ESC l 1 off. Values other than 0 or 1 are ignored.
- ESC ? replies `IW10C` plus CR (no sheet-feeder flag, by user choice). Paint256 enables Color only after this reply. The CR is required.
- Tab stops: `ESC ( list.` clears all and sets the list. `ESC u n` adds one. `ESC ) list.` clears the listed stops. `ESC ~` clears all. TAB goes to the next stop. Up to 32, stored in inches at entry. Values outside 1..dpi and a 33rd stop are dropped. A malformed list is ignored through its period.
- ESC H and ESC c page length: when the head is already past the new length, the page ends at its old length, so text above the head is kept (`fw_set_page_len`).
- ESC c (soft reset): clears tab stops, bold, sub/superscript, double width, and the ribbon (back to black). It restores CR/LF/FF printing (`fw_soft_reset`). It keeps custom characters and leaves the 8th bit Included (user decision; the manual says Ignore).
- Bold: ESC ! on, ESC " off. Printer reset clears it. Bold draws a one-canvas-dot overstrike of each glyph column. NLQ: ESC M or ESC a 2 on; ESC m or ESC a 0/1 off. NLQ draws a double strike of the existing glyphs, not the real 16×18 font. Bold and NLQ are approximations, not checked against a real printer.
- ESC a n (print quality) and ESC s n (proportional spacing) are consumed and ignored. Proportional spacing is not applied, so text keeps fixed cells. ESC m n reads one digit and ignores it (it also turns NLQ off, as ESC a 0 does). The user chose this behavior over the manual, which conflicts on ESC m.
- Double width: CTRL-N on, CTRL-O off. Each dot column prints twice. The .txt keeps one character per cell.
- Underline: ESC X on, ESC Y off.
- Sub/superscript: ESC x superscript (top 5 dot rows), ESC y subscript (bottom 5), ESC z normal. `fw_squash()` squashes each 9-row cell to 5 rows, and a band with any ink sets its row. This is crude, and not checked against a real printer.
- Custom characters: ESC - (8-dot max, default) and ESC + (16-dot max) start a load. Each load is KEY, WIDTH, and column DATA bytes, ended by CTRL-D. ESC ' or ESC . selects custom mode. ESC S after ESC ' key prints one symbol. ESC * maps 32–111 to keys 160–239. ESC $ returns to standard. An unloaded key prints blank. A character wider than the max is skipped, but its data is still read. ESC - and ESC + each erase all loaded characters. Loading bypasses the 8th-bit mask. Not checked against the manual: a skipped key keeps any earlier definition, and an invalid width code takes no data.
- Ribbon: ESC K 0–6 selects the ink (Table 8-6). Digits 7–9 are ignored. Overprinted inks multiply, so K4 (orange) renders as red (236,0,0), an approximation. There is no ribbon detection, so any ESC K prints in color. A color page is written as RGB, and a black-only page keeps the 1-bit PNG.
- MouseText: ESC & on, ESC $ off. Codes 0x40–0x5F use the KEGS glyphs in `fw_mousetext` (`filewriter_font.h`). High-ASCII MouseText (ESC Z) is not implemented (user decision). MouseText cells are blank in the .txt.
- Glyphs are hand-drawn in `filewriter_font.h` (7×9 cell): digit tops, 6, V, W, the tilde, lowercase a–z (x-height rows 2–6, ascenders from row 0, descenders to rows 7–8), accented lowercase (0x87–0x9F, ÿ), accented capitals Ä Å É Ñ Ö Ü (0x80–0x81, 0x83–0x86), and 0xDB ¤ (was €). Ç (0x82) is unchanged. These are approximations. Hermes does not use this table: its Standard and Text Only prints are guest-font bitmaps.
- Page carry: a glyph that crosses the page bottom is split. The part below the edge is carried to the top of the next page (`fw_page_end`, `fw_spill_rows`). A carry still pending at port close or exit is written as its own page (`fw_flush_port`). After FF, the carry sits at the top, so text printed right after FF overlaps it. The user chose to keep this.
