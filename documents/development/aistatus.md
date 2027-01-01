# AI status

**Version 1.2 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (26th December 2026).

Read this first. It is for whoever picks the project up.

## What it is

An emulator of the Camputers Lynx, 48K and 96K, for the Olimex ESP32-P4-PC and for the PC with SDL3. Everything works but disks (`plans.md`, step 11).

It follows the reference design, `/aux/systems/common/reference.md`.

## Where things are

| | |
| --- | --- |
| `source/lynx` | The application : options, ROMs, keys, menu, settings |
| `source/components/lynx` | The machine : `components/lynx.md` has its files |
| `source/shared/parts/z80` | The Aquarius+'s Z80, with `Z80_M1WAIT` and `Z80_TRAP` added |
| The other components | The X16's |
| `hardware.md` | How the Lynx works, each fact with its source |
| `disks/tapes`, `documents/reference` | Tapes, and the ROMs, manuals and schematics. Not committed |

## Working rules

- **The board is shared.** Use it only when the owner says so for that time. `make compile` is always all right.
- Build for the PC and the board, and run `tests.md`, before each commit.
- **Commit at the end of each stage, and push it.** It is https://github.com/esp32-systems/camputers-lynx. GitHub builds each push, and makes the releases : `github.md`, which says what to check first.
- Change a document in the same commit as what it describes. Take things out of `todo.md` when they are done.
- No code is copied from MAME or Jynx.

## Known traps

- The tape trap at $0B65 must select 6845 register 12, as the ROM does : its stop routine ($0CFB) writes 0 to the register selected, and otherwise moves CURSOR.
- `LYNXIsReady()` is found by traps in the ROM's line input ($16E5, $16F0), so a ROM without them is never ready.
- While it starts up it runs flat out, and is silent.
- A second set of numbers in a tape's name, such as `(2)`, is read as part of a set.

## History

What follows was written as it was done, from 16th December 2026. Names of files and keys in it are those of the time.

### 16th December 2026 : steps 4 to 8 written, and on the board

- `source` builds again, for the PC (`make emulator`) and the board (`make compile`, `make upload`). On the board a frame takes 5.7ms of 20ms (28% busy).
- Tested on the PC and the board : all three ROMs boot, typing, reading the screen, loading tapes, `control.py`. PC only : `SAVE`, and all the tapes in `tapes/` (93, numbered sets as one).
- The menu (`lynx_menu.c`) has the QL emulator's design : F12 the settings, F7 the tape list. `control.py key <usb code>` presses keys, for testing it.
- `scripts/compliance.py` (`-r` for the PC) : 70 checks of the banks, ports, keyboard, joystick ports, timing, interrupt, BREAK, picture and BASIC on both models. All pass on the PC and the board. (It has what zx84's unit tests check, damieng-zx/zx84 tests/lynx, written from `hardware.md`. They differ on two points : zx84 allows video RAM access without VSEL, and interrupts from VSYNC.)
- Sound : `BEEP` measured on the PC, 545Hz for 1000 cycles in 1.83s. Not listened to ; gamepads not tried.
- Step 9 : a frame is 80384 T-states (314 lines), a wait in each opcode fetch with the ROMs on. Checked by the compliance script, not against a real Lynx.
- Programs' own loaders read bits through $62A3 (the ROM's $0CD4, trapped) : the Level 9 adventures.
- `assembler`, `dump`, `simdisc` and `panik` (48K) are only loaders ; `power blaster` has a bad checksum ; `star rover` has no PROC ENDGAME.

### 16th December 2026 : steps 2 and 6, more tapes

- `documents/hardware.md` : no *(check)* left but in its section 7. New : the IM6402 UART at $82 / $84 (the 96K's serial printer), port $80 bit 0 switches the speaker, the tape is switched by the 6845's R12 (bits 4 and 5), the tape format and speeds, the 48K's RAM decoding, the read path (ROM, then user RAM and the video latch on one bus), IC73's open input is `/RDEN0`, the expansion plug as the manual's, the `.LDF` format.
- `documents/library/references.md` : Mike Panter's disassembly of the ROMs (online, not copied).
- `scripts/tap2wav.py`, `scripts/wav2tap.py` (step 6). The round trip test and the cassette effects are in the session scratchpad.
- The debugger : blue bars above and below, centred, the disassembly in lower case.
- `tapes/games` : 21 more from `LynxSoftware.zip` (Jet Set Willy (96K) among them), and better copies of `mazeman` (without the junk after it) and `power blaster` (its checksum right). All 23 load and run. A second Gridtrap is `gridtrap (alt).tap`, and a one file Panik `panik, one file (96k).tap` (a name ending (2) would be read as a part).
- A start up beep (ending the flat out start at the first DAC write) was tried and taken out : not worth it.
