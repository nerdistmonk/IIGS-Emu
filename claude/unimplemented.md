# unimplemented

Dropped or accepted by the user ("will not fix"). The decisions here are the user's. Do not reverse them without asking. Finished work is in `completed.md`, open work is in `plan.md`.

## Dropped or accepted by the user

- Right-mouse bind discussion: dropped. Do not raise it again.
- AppleWorks GS Edit>Copy and Edit>Paste make no Scrap Manager calls on any `$E1` entry, so the clipboard bridge does not cover them. Out of scope by decision.
- FileWriter idle save does not cover continuous printing. With no 1 s gap between bytes, a crash or SIGKILL still loses the page. The user chose not to add a periodic save.
- FileWriter ESC c has no direct test on the user's build. Accepted: WordPerfect sends ESC c at job start and mid-job, so the user's WordPerfect prints exercise it.
- MyWord prints black. Its Color job sends only `ESC K 0` (72 commands, all digit 0), so this is not a FileWriter bug. Paint256 Color prints RGB after the `IW10C` reply.
- SHR blocks text-page copy.
- No default gamepad bindings. Every controller is different, so the user binds sticks and buttons under Remap Controls.
- ESC c (soft reset) leaves the 8th bit Included (the manual says Ignore).
- ESC m n reads one digit and ignores it (it also turns NLQ off, as ESC a 0 does). The user chose this over the manual, which conflicts on ESC m.
- ESC ? reports no sheet-feeder flag.
- High-ASCII MouseText (ESC Z) is not implemented.
- After FF, a page-carry sits at the top, so text printed right after FF overlaps it. The user chose to keep this.
