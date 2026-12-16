# Status : where the work is, for resuming

Written 16th December 2026. The plan is `documents/plan.md` ; its order of work is section 4.

## Done

| Step | | Where |
| --- | --- | --- |
| 1 | The skeleton | Git repository, branch `main`, on Codeberg |
| 3-9 | Boot, keyboard, `control.py`, tapes, menu, sound and joysticks, timing | See the end |
| - | The manuals typeset : `96k.pdf`, `dos.pdf` (reconstructed), `joystick.pdf`, `forth.pdf`, `48k.pdf` | `documents/manuals` |
| - | `documents/hardware.md` : checked against the schematic (16th December) : the decoders, both latches, the data bus, the DAC, the 6845's select, INT from CURSOR, an NMI from port $84 bit 7, and how the CPU reaches the video RAM (VSEL, ESEL, DSEL) | `documents` |

## Step 1, as it stands

- From `/aux/claude/c65-emulator` : `source/environment`, `source/runtime`, the hardware layer (`common display usb keyboard hid sound storage`), `control` (not built yet), `include`, `CMakeLists.txt`, `linker.lf`, `idf_component.yml`, `scripts/control.py`, `scripts/bin2c.py`, `Makefile`, `LICENSE`, `.gitignore`.
- `source/library` is `source/components` : the ESP-IDF component is `components` (`REQUIRES components`), the runtime's `LIBDIR` and `board.make`'s state check use it. `c65pc.h` is `lynxpc.h`, `c65pc_download` is `lynxpc_download`, the SDL window is "Lynx Runtime System".
- `hello` and the test apps are not copied ; nor are the C65's parts (`cpu4510 cpu65c02 vic3 sid cia dma c65`), the demos or the disks.
- From `/aux/claude/old/enterprise-plus` : `components/z80` (the Z80, disassembler, debugger), `scripts/z80gen.py`, `documents/library/z80.md`. Wired into both CMakeLists as the enterprise's was (the debugger's font always built).
- `source/apps/lynx` : starts the hardware layer, runs a Z80 test (the sum of 1 to 100) in a flat 64K and logs it, then idles with the debugger on F10. Replaced in step 3.
- Checked on the PC : `make emulator` builds (`-Werror`), `build/lynx -headless` logs `Z80 test : sum 1..100 = 5050 (right)`. (Run under a pipe, the log needs `stdbuf -o0` : stdout is buffered.)
- The board build : `make compile` in `source/apps/lynx` builds the firmware. Not yet flashed or run on the board.

## To do next

1. Step 11 : disks (the DOS pack, `.LDF` images).
2. Step 12 : the documents.
3. `wav2tap.py` on a real recording, when there is one.

Done on 16th December : the plan reviewed and brought up to date ; step 2 (`documents/hardware.md` has the schematic, ROM and disassembly findings, what is left in its section 7) ; step 6 (`tap2wav.py`, `wav2tap.py`) ; the remote is Codeberg (`origin`).

## Notes

- 16th December, (since finished : see the end) steps 3-9 were part done, and `source` did not build. Step 3 (boot) worked for all three ROMs before the interfaces were changed for steps 4-9 : `lynx_module.h` and `lynx_local.h` are the new ones, `lynx_machine.c`, `lynx_keyboard.c` and `apps/lynx/main.c` still use the old. To write : `lynx_traps.c`, `lynx_tape.c`, `lynx_joystick.c`, `lynx_sound.c`, `lynx_config.c`, `lynx_menu.c`, the text screen, `control` and `control.py`. `z80_execute.h` has `Z80_M1WAIT` and `Z80_TRAP` (ED ED n).
- Found, not yet in `hardware.md` : the dot clock is 6MHz and a 6845 character 750KHz (16/3 T-states), not 1.5MHz ; port $80 bits 2 and 3 are active low ; the ROM sockets, $4000 too, keep RAM off the bus when the ROMs are read ; IC71 adds a wait to every M1 while the ROMs are read enabled (the TAPE rates agree) ; CURSOR is at the end of the last line shown.
- The tape trap at $0B65 must select 6845 register 12, as the ROM does : its stop routine ($0CFB) writes 0 to the register selected, and otherwise moves CURSOR.
- `tapes/tests/vsel.tap` (source `vsel.asm`, made with `scripts/maketap.py`) : fills the screen in a new colour each pass, SPACE changes between frame blanking only (DSEL) and switching VSEL. `vselbasic.tap` is the same from BASIC (its CODE lines do the writing), `vselflash.tap` only switches VSEL with `OUT 128,32` and `OUT 128,0` ; their listings are the `.txt` files.

- 16th December : the 48/96K schematic (KiCad) is in `documents/schematic96k` ; the manuals are typeset into `documents/manuals`, listed in `documents/library/references.md`. The scans were removed. No CP/M (128K). The typesetter is `source/scripts/typeset.py` ; its sources (marked-up text) are kept outside the repository.

- 16th December : `roms/` (given) identified and renamed, `documents/library/roms.md`. `software/` (given, TOSEC zips of `.tap` files) renamed : lower case ; years, publishers, authors, countries and languages taken out ; `(96K)` and `(96K-128K)` are `(96k)`, `(48k)` and `(tape n of m)` kept, `(48K-96K-128K)` dropped ; the 128K only ones deleted. `moonfall (fr)` keeps its language, as it would have the same name as `moonfall`. The names inside the zips are not changed. Later the same day : `(tape n of m)` became `(n)`, the `[...]` parts were taken out, and where two names then met the best was kept (plain, then `[a]`, then `[b]`) and the rest deleted (11 files) ; `moonfall [instructions only]` is `moonfall instructions`. 103 zips. Then each zip (all held one `.tap`) was unzipped to `name.tap`, named as its zip, and the zip removed. The folder is now `tapes/` (renamed by the user). Commits and pushes include `tapes/`, `roms/` and any disks.

- `components/control` is copied but not in the parts lists (it uses the C65's interface). It comes back in step 5, adapted ; `control_module.h` is not in `lynxpc.h` until then. The runtime's `-control` / `-uart` options are still there (serial.c), with nothing on the other end.
- The test harness and tools used are in the session scratchpad, not the repository.

## 16th December 2026 : steps 4 to 8 written, and on the board

- `source` builds again, for the PC (`make emulator`) and the board (`make compile`, `make upload`). On the board a frame takes 5.7ms of 20ms (28% busy).
- Tested on the PC and the board : all three ROMs boot, typing, reading the screen, loading tapes, `control.py`. PC only : `SAVE`, and all the tapes in `tapes/` (93, numbered sets as one).
- The menu (`lynx_menu.c`) has the QL emulator's design : F12 the settings, F7 the tape list. `control.py key <usb code>` presses keys, for testing it.
- `scripts/compliance.py` (`-r` for the PC) : 70 checks of the banks, ports, keyboard, joystick ports, timing, interrupt, BREAK, picture and BASIC on both models. All pass on the PC and the board. (It has what zx84's unit tests check, damieng-zx/zx84 tests/lynx, written from `hardware.md`. They differ on two points : zx84 allows video RAM access without VSEL, and interrupts from VSYNC.)
- Sound : `BEEP` measured on the PC, 545Hz for 1000 cycles in 1.83s. Not listened to ; gamepads not tried.
- Step 9 : a frame is 80384 T-states (314 lines), a wait in each opcode fetch with the ROMs on. Checked by the compliance script, not against a real Lynx.
- Programs' own loaders read bits through $62A3 (the ROM's $0CD4, trapped) : the Level 9 adventures.
- `assembler`, `dump`, `simdisc` and `panik` (48K) are only loaders ; `power blaster` has a bad checksum ; `star rover` has no PROC ENDGAME.

## 16th December 2026 : steps 2 and 6, more tapes

- `documents/hardware.md` : no *(check)* left but in its section 7. New : the IM6402 UART at $82 / $84 (the 96K's serial printer), port $80 bit 0 switches the speaker, the tape is switched by the 6845's R12 (bits 4 and 5), the tape format and speeds, the 48K's RAM decoding, the read path (ROM, then user RAM and the video latch on one bus), IC73's open input is `/RDEN0`, the expansion plug as the manual's, the `.LDF` format.
- `documents/library/references.md` : Mike Panter's disassembly of the ROMs (online, not copied).
- `scripts/tap2wav.py`, `scripts/wav2tap.py` (step 6). The round trip test and the cassette effects are in the session scratchpad.
- The debugger : blue bars above and below, centred, the disassembly in lower case.
- `tapes/games` : 21 more from `LynxSoftware.zip` (Jet Set Willy (96K) among them), and better copies of `mazeman` (without the junk after it) and `power blaster` (its checksum right). All 23 load and run. A second Gridtrap is `gridtrap (alt).tap`, and a one file Panik `panik, one file (96k).tap` (a name ending (2) would be read as a part).
- A start up beep (ending the flat out start at the first DAC write) was tried and taken out : not worth it.
