# Validation

Programs from outside that were tried, and what was seen.

On 16th December 2026 all the tapes (93, and 23 games again later) were loaded, on the PC. They run, but for :

| Tape | What was seen |
| --- | --- |
| `assembler`, `dump`, `simdisc`, `panik` (48K) | They are only loaders : "Bad Tape", as the rest isn't there |
| `star rover` | It stops, as it has no PROC ENDGAME |

On 25th December 2026, when the shared parts and the Z80 were replaced, 121 programs were run for 2,500 frames (50 seconds) before and after : 116 tapes, and BASIC on each machine, `BEEP`, and `SAVE` and `LOAD`. **The picture, all the memory, the registers, every sample of sound and the tape saved were the same in every one.** They were left at their first screens, so games weren't played.

On 26th December 2026 the 96K's disks were tried with Lynx DOS 1.0, on the PC :

| Disk | What was seen |
| --- | --- |
| JM Utilities (200K) | Its files are listed. `ZEN`, an assembler, starts, and so does the BASIC program `INSTALLER` |
| Lynx Revival Group, volume 1 (800K) | Its files are listed |
| CP/M 2.2 | It starts, and then sets up the 128K's screen, which isn't emulated |
| Empty ones, 200K and 800K | Formatted, saved to, and loaded from again, with both drives (`source/tests/disk/disk.py`) |

On the board, the same day : the files listed, a program loaded and saved on the 200K disk, `ZEN` started from the second drive, and the 70 compliance checks all passed.
