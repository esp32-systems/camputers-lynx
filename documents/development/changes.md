# Changes

Newest first.

## 1st January 2027 : version 1.6

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.5

- **On the SD card, everything but the ROMs is in `/software/camputers-lynx`**, which was `/camputers-lynx`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/camputers-lynx`.
- **The function keys are the computer's own again** : of those that controlled the emulator only Ctrl-F12 (turbo) is left, and the rest is in the menu (Print Screen).
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.4

- **On the SD card, the ROMs go in `/systems/roms/camputers-lynx`**, which were in `/roms`. **Everything else is in `/camputers-lynx`**, which was `/lynx`. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/camputers-lynx`**, if it is there and nothing has been chosen yet, and not at the top of the card. What `SAVE` makes is in `saved` in it, not in `/saved`.
- **The lists of files show everything.** What can't be used here is grey, after the rest.
- **The disk system's ROM is only there once a disk has gone in**, so Jet Set Willy runs on the 96K. The ROM covered the memory that it uses.

## 28th December 2026 : version 1.3

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : `joy up 10` is `joy up:10`, `load <file>`, for one on the storage, is `start`, `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.
- **The debugger's cycles are those since the frame began**, in decimal.
- **The debugger's names are green and its values cyan**, in columns.

## 26th December 2026 : version 1.2

- **The 96K has its disks** : Lynx DOS, two drives, and `.ldf` files of 200K and 800K. They are chosen in the menu, with `-disk`, or `control.py disk`. "New disk, in B" makes one. It needs `lynxdos.rom` (`../roms.md`).
- **Typing waits for the disk.** What was typed while a disk was being formatted would have been lost.
- **`source/tests/disk/disk.py`** formats, saves and loads on both sizes of disk.

## 26th December 2026 : version 1.1

- **The board's green LED flashes while something loads.**
- **The first gamepad is both joysticks**, as some games (Centipede) only read the right one. "First gamepad is" in the menu changes that.
- **"Load and run the tape" in the menu** runs the one that is in, and only asks for one if there is none.
- **The menu doesn't flash** as the selection moves : only the rows that changed are drawn.
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.

## 25th December 2026 : version 1.0

- **Version 1.0 is released.**

## 25th December 2026 : the reference design

It now follows `common/reference.md`. No program's picture, memory or sound changed (`../validation.md`).

- **The ROMs are files**, in `/roms/lynx` on the SD card, and no longer built in or in the repository (`../roms.md`).
- **The tapes, manuals and schematics are out of the repository** too, as they aren't ours to publish. They are still in the owner's copy, in `disks/tapes` and `documents/reference`, and in older commits.
- **Layout** : `source/lynx` is the application, and `disks/` the PC's storage. The compliance checks are in `source/tests/compliance`.
- **The shared parts** (common, display, USB, HID, keyboard, sound, storage, ROMs, network, the build and the runtime) are the X16's.
- **The Z80 is the Aquarius+'s**, which is faster. It was given two things for the Lynx : a wait on each opcode, and the ROM traps.
- **The menu** is on Print Screen as well as F12, and looks like the others'. F7's list of tapes is in it, as "Load and run a tape".
- **The debugger** is on Scroll Lock, which was F10. Ctrl-F12 is turbo, and Ctrl-Escape starts the Lynx again.
- **Options** : `-speed`, `-frames`, `-screenshot`, `-dump` and `-wav` are new. `-speed 0` was `-fast`. `-set1` is still there, and the same as `-48k`.
- **The settings file** has a new form, and on the board is in `/lynx`, so they need choosing again.
- **`control.py`** : `load` (was `tape`), `tape` (was `insert`), `machine` (was `model`), `port` (was `in` and `out`) and `memory` (was `peek -p`). `key` takes names. New ones are `roms`, `menu`, `joy`, `run`, `speed`, `bench` and `cores`.
- **Speed** : it can run at up to 16 times. A frame that is late is run but not drawn.
