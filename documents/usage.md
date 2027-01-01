# Using the Camputers Lynx emulator

This emulates the 48K and 96K Lynx. It runs on the Olimex ESP32-P4-PC board, and on a PC with Linux or Windows.

`install.md` has how to install a ready made version. `roms.md` has the ROMs it needs.

## Building it

For the PC it needs CMake, a C compiler, SDL3 and libcurl. For the board it needs PlatformIO.

```
make -C source/lynx run          build it for the PC, and run it with disks/ as its storage
make -C source/lynx emulator     only build it : build/lynx
make -C source/lynx upload       build it for the board, and send it over USB-C
make -C source/lynx compile      only build that
```

Options go after `ARGS=`, in quotes : `make -C source/lynx run ARGS="-96k"`.

## Options

| Option | Does |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-48k`, `-set2`, `-96k` | Which Lynx : a 48K, a 48K with ROM set 2, or a 96K. Without one, the last that the menu chose, and at first a 48K |
| `-load <file>` | Put a tape in, and load its first program. If it needs a 96K, that is used |
| `-disk <file>`, `-disk1 <file>` | Put an `.ldf` disk in the 96K's drive A, or B |
| `-run` | And run it. A program that starts itself does anyway |
| `-speed <n>` | Run at n times the speed, 1 to 16. 0 or `max` is as fast as it will go |
| `-type <text>` | Type this, when BASIC is ready. `\n` is RETURN |
| `-padkeys` | Gamepad 1 presses the cursor keys and space |
| `-black` | Show blanked parts of the picture black, as a Lynx does, not grey |
| `-rom <file>` | Another ROM for that Lynx, from $0000 |
| `-frames <n>` | Close after n frames (a 50th of a second each) |
| `-screenshot <file>` | Save the display, as a PPM file, when it closes |
| `-dump <file>` | Save the memory, all 96K of it, and the registers, when it closes |
| `-wav <file>` | Record the sound |
| `-control [port]` | Listen for `control.py` on TCP port 6565, or another |
| `-debug` | Start in the debugger, stopped |
| `-headless` | No window or sound |
| `-storage <dir>` | The storage directory, instead of the current one |

`build/lynx --help` lists them all.

```
build/lynx -storage disks -load tapes/games/centipede.tap -run
build/lynx -headless -type 'PRINT 6*7\n' -frames 500 -screenshot out.ppm
```

## Keys

| Key | Does |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger : stop, and run again |
| Ctrl-F12 | Turbo : as fast as it will go, and back to normal |
| Ctrl-Escape | Start the Lynx again, clearing the memory |
| Pause | BREAK |

The Lynx's other keys are where they are on a Lynx, so on some PC keyboards a few symbols are on other keys : `:` is on `'`, and `@` on `=`.

The first USB gamepad is both of the Lynx's joysticks, as some games (Centipede) only read the right one. If there are two gamepads they are the left and the right. "First gamepad is" in the menu can make it only one of them. The numeric keypad (8, 2, 4, 6, and 0 or Enter to fire) goes with the first.

## The menu

Ctrl-F11 opens it over the display, and the Lynx stops until it is closed. Up and Down choose, Left and Right change, Return does it, and Ctrl-F11 or Escape closes it. In a list of files Page Up and Page Down move faster, and Escape goes back.

| Item | |
| --- | --- |
| Reset | The memory is kept |
| Reset, clearing the memory | As if it had been turned off and on |
| Load and run the tape | The tape that is in, or if there is none it asks for a `.tap` file. The Lynx starts again, as a 96K if it needs one, and its first program is loaded and run |
| Tape | Only put one in, or take it out |
| 96K's disk A, disk B | Put an `.ldf` disk in, or take it out |
| New disk, in B | Makes an empty 200K one, `new.ldf`, in the directory last looked in. `EXT FORMAT "B:"` makes it ready |
| Machine | 48K, 48K with ROM set 2, or 96K. It starts again |
| Joystick interface | Fitted, or not |
| Gamepad as keys | Gamepad 1 presses the cursor keys and space |
| Blanking | The parts of the picture that are blanked, while a program has the video RAM : grey, so they can be seen, or black, as on a Lynx |
| Speed | Normal, 2, 4 or 8 times, or Turbo |

The settings, and which tape and disks are in, are kept in `lynx.cfg` (on the SD card, in `/software/camputers-lynx`).

## Disks

They are for the 96K, and need its DOS ROM (`roms.md`). `.ldf` files are 200K (40 tracks, one side) or 800K (80 tracks, two sides). What is written goes to the file about a second later.

`XROM` starts Lynx DOS. It takes some of BASIC's memory, so it isn't started for you. Then :

| Command | |
| --- | --- |
| `EXT DIR` | What is on the disk. `EXT DIR "B:"` is the other drive |
| `EXT LOAD "NAME"`, `EXT SAVE "NAME"` | A BASIC program. `"B:NAME"` is on the other drive |
| `EXT MLOAD "NAME"` | Machine code. `EXT INFO "NAME"` says where it starts (Exec), for `CALL` |
| `EXT FORMAT` | Clear the disk, and make it ready |

## Tapes

- **`.tap` files** hold what is on a tape, without the leaders. One can have several programs.
- **A tape in parts**, named `name (1).tap`, `name (2).tap` and so on, is read as one. Choose the first.
- **`LOAD "name"`** finds the program on the tape that is in, and loads it at once. `LOAD ""` takes the next.
- **`SAVE "name"`** makes `saved/name.tap` (on the board, in `/software/camputers-lynx`), which is then the tape in. `LOAD` looks there too. The tapes you have are never changed.
- **A real cassette** : `source/scripts/wav2tap.py` makes a `.tap` of a recording, and `tap2wav.py` does the opposite.

## The debugger

Scroll Lock stops the Z80 and shows the debugger : the code around PC, the registers, memory, and the Lynx's latches.

| Key | |
| --- | --- |
| F5, Escape, Scroll Lock | Run (until Scroll Lock or a breakpoint) |
| F7 | Step one instruction |
| F8 | Step over |
| F9 | Set a breakpoint at the code address |
| F2 | Code address back to PC |
| F1 | Reset |
| 0-9, A-F | Type a code address ; with SHIFT or CTRL, the memory address |
| Up, Down | The memory, a screenful back or on |
| TAB (held) | Show the Lynx's display |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py try game.tap         copy a tape to the SD card, and run it
control.py type 'PRINT 6*7\n'   type
control.py shot                 save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
