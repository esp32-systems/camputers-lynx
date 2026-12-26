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
| Print Screen, or F12 | The menu |
| Scroll Lock | The debugger : stop, and run again |
| Ctrl-F12 | Turbo : as fast as it will go, and back to normal |
| Ctrl-Escape | Start the Lynx again, clearing the memory |
| Pause | BREAK |

The Lynx's other keys are where they are on a Lynx, so on some PC keyboards a few symbols are on other keys : `:` is on `'`, and `@` on `=`.

The first USB gamepad is both of the Lynx's joysticks, as some games (Centipede) only read the right one. If there are two gamepads they are the left and the right. "First gamepad is" in the menu can make it only one of them. The numeric keypad (8, 2, 4, 6, and 0 or Enter to fire) goes with the first.

## The menu

Print Screen opens it over the display, and the Lynx stops until it is closed. Up and Down choose, Left and Right change, Return does it, and Print Screen or Escape closes it. In a list of files Page Up and Page Down move faster, and Escape goes back.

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

The settings, and which tape and disks are in, are kept in `lynx.cfg` (on the SD card, in `/lynx`).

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
- **`SAVE "name"`** makes `saved/name.tap`, which is then the tape in. `LOAD` looks there too. The tapes you have are never changed.
- **A real cassette** : `source/scripts/wav2tap.py` makes a `.tap` of a recording, and `tap2wav.py` does the opposite.

## The debugger

Scroll Lock stops the Z80 and shows the debugger : the code around PC, the registers, memory, and the Lynx's latches.

| Key | |
| --- | --- |
| F5, Scroll Lock | Run (until Scroll Lock or a breakpoint) |
| F7 | Step one instruction |
| F8 | Step over |
| F9 | Set a breakpoint at the code address |
| F2 | Code address back to PC |
| F1 | Reset |
| 0-9, A-F | Type a code address ; with SHIFT or CTRL, the memory address |
| TAB (held) | Show the Lynx's display |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator, on the board over its USB-C cable or on the PC (`-r`, with the emulator started with `-control`). Run it alone for all the commands.

| Command | |
| --- | --- |
| `ls`, `get`, `put`, `rm`, `mv`, `mkdir` | Files on the SD card |
| `roms` | Put the ROMs on the SD card |
| `load <file>`, `tape [file]`, `in` | Load and run a tape, only put one in, and show which is in |
| `disk <0 \| 1> [file \| -]` | Show what is in a drive, change it, or take it out |
| `machine [48k\|48k2\|96k]` | Show the machine, or change it |
| `type <text>`, `ready`, `screen` | Type, wait for BASIC, and read the screen |
| `key <keys>`, `joy <player> <buttons>` | Press keys, or hold a joystick |
| `menu`, `shot [file]` | What the menu shows ; save the display, as a PNG file |
| `reset`, `pause`, `resume`, `run <frames>`, `speed [n]` | |
| `regs`, `peek`, `poke`, `memory`, `pages`, `port` | The registers, memory, latches and ports |
| `bench`, `cores` | How fast it goes, and what each core is doing |

```
python3 source/scripts/control.py put game.tap tapes/
python3 source/scripts/control.py load /tapes/game.tap
python3 source/scripts/control.py type 'PRINT 6*7\n'
```
