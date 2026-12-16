# Camputers Lynx Emulator : the plan

Written 16th December 2026. A plan for a Camputers Lynx emulator, the 48K and 96K models, on the Olimex ESP32-P4-PC board, with the same code on a PC (SDL3). It is built the way `/aux/claude/c65-emulator` is, with the Z80 from `/aux/claude/old/enterprise-plus`.

**To check** : the hardware facts below are from memory. Each one marked *(check)* has to be checked against the 48K / 96K schematic and the manuals (`documents/library/references.md`), MAME's `camplynx.cpp`, Jynx and the ROM's disassembly before it is written (for information only : no code from MAME or Jynx is copied, section 7). What is found goes in `documents/library/*.md`.

## 1. What it is

The Lynx : a Z80A at 4MHz, a Motorola 6845 CRTC, three bit planes of video RAM (blue, red, green, 8 colours), a 6 bit DAC for sound, a 10 row keyboard matrix and a cassette interface. BASIC is in ROM.

| | 48K | 96K |
| --- | --- | --- |
| ROM | 16K (two 8K), two versions | 20K (8K, 8K, 4K) : a later BASIC with more keywords |
| User RAM | 16K | 64K |
| Video RAM | 32K, in two banks | 32K, the same |
| Notes | The first model | Bank switching extended ; the 96K's BASIC has more commands, and the disk system (DOS) can be fitted |

The 128K (6MHz) is not in this plan.

The goals, as for the C65 and the QL :

- One library of parts (`source/components`). Only the hardware layer differs between the board and the PC.
- Boots a real Lynx ROM to BASIC, on the board's HDMI, with a USB keyboard. Both models, chosen in the menu.
- Programs from the SD card (tape images), without real tape hardware.
- The debugger, the menu, flat out, `control.py`, `-headless`.
- Its documents, in the same places and the same style.

## 2. What is taken from where

| From | Lynx | |
| --- | --- | --- |
| c65 `source/environment/` | Copied | Makefiles, PlatformIO project, sdkconfig, `commit.cmake`, `download.cmake`. `c65pc` → `lynxpc`. |
| c65 `library/common display usb keyboard hid sound storage` | Copied | The hardware layer, board and PC (RUNTIME) versions. Unchanged but for names. |
| c65 `source/runtime/` | Copied | The SDL3 runtime. |
| c65 `library/control` | Adapted (step 5) | The protocol is kept. Registers (Z80), memory and screen commands changed for the Lynx. Kept in the tree, not built, until then. |
| c65 `scripts/control.py`, `bin2c.py` | Copied, adapted | |
| enterprise-plus `library/z80` | Copied | The Z80 (passes ZEXDOC and ZEXALL), its disassembler and its debugger (F10). `scripts/z80gen.py` makes its decoders. |
| c65 `library/` | Renamed | `source/components` (the ESP-IDF component is `components`). |
| c65 `apps/hello test*` | Not copied | |
| c65 `cpu4510 cpu65c02 vic3 sid cia dma c65` | Not copied | Replaced by `z80`, `crtc6845`, `lynx` (below). |
| c65 `c65_diskmenu.c` | Adapted | The menu. |
| c65 `scripts/makedisk.py`, `basic.py` | Replaced | `maketap.py` (files to a tape image) ; BASIC text to a tape program, if wanted. |

The working rules come over too : the file header style, the commit message style, documents updated when what the user sees changes, each step its own pull request.

## 3. The parts

```
source/components/
    common display usb keyboard hid sound storage     (from the C65 emulator)
    z80             The Z80, its disassembler, debugger/   (from enterprise-plus)
    control         control.py's server                     (adapted, step 5)
    crtc6845        The 6845 : registers, the frame's timing, the display address, cursor
    lynx            The machine :
                      lynx_machine.c    memory map, bank switching, the frame loop, the model
                      lynx_io.c         the I/O ports
                      lynx_video.c      the three planes to the display, a line at a time
                      lynx_keyboard.c   PC keys to the Lynx's matrix, gamepads to the keys
                      lynx_joystick.c   the Joystick Interface pack : ports $7A / $7B from the gamepads
                      lynx_sound.c      the DAC (and the tape's sound)
                      lynx_tape.c       tape images : the ROM's tape routines trapped
                      lynx_disk.c       the 96K's disk controller and drives, .LDF images
                      lynx_screen.c     the screen as text (control.py screen, "ready")
                      lynx_menu.c       the menu (F12)
source/apps/lynx/   The emulator
source/scripts/     control.py, bin2c.py, z80gen.py, maketap.py, wav2tap.py, tap2wav.py
documents/          system.info, limits.md, gettingstarted.md, install.md, hardware.md,
                    roms.md, library/*.md, scripts/*.md, the ROMs
```

### 3.1 The CPU (z80)

The enterprise-plus Z80, as it is. The machine defines `Z80_READ`, `Z80_WRITE`, `Z80_FETCH`, `Z80_IN`, `Z80_OUT` and includes `z80_execute.h`, so memory access is inlined. Already passes ZEXDOC and ZEXALL ; the test harness for those is brought over if the core is changed. The skeleton (step 1) runs a small program through it.

The Lynx makes the Z80 wait when it uses the video RAM *(check : how long, and whether only while the 6845 is showing the picture)*. A first version uses a fixed factor, tuned so a BASIC loop runs at the Lynx's speed (as the QL's 68008 bus was done).

### 3.2 Memory and banks (lynx_machine.c)

*(check all of this)* :

- ROM at $0000 : 16K on the 48K, 20K on the 96K ($0000-$4FFF). Reading the ROM's space can be switched to RAM on the 96K.
- User RAM : 16K on the 48K ; 64K on the 96K, under the ROM.
- Video RAM : two 16K banks. Bank 2 : blue and red planes ; bank 3 : the alternative green and green planes *(check)*. Each plane is 8K : 256 x 248 pixels a bit each, 32 bytes a line.
- A bank latch (an `OUT` to a port, its bits choosing which banks the Z80 reads and which it writes ; writes can go to more than one bank at once, which the ROM uses to clear the screen). The latch and the video control latch are at ports decoded from few address bits *(check : $7F and $80, and their mirrors)*.
- RAM in internal memory on the board : it is only 96K + 32K, so all of it fits, no PSRAM.

### 3.3 Video (crtc6845, lynx_video.c)

- The 6845's registers at ports $86 / $87 *(check)*. Only what the Lynx's ROM sets is needed at first : the display start address, the number of lines and columns, so a program that scrolls or moves the screen with the 6845 works.
- The picture : 256 x 248, a pixel from each of the three planes making 8 colours. The video control latch chooses green or the alternative green, and blanking *(check)*.
- Output : scaled to the display (1024 x 768), 3 across, 3 down, centred (768 x 744) : the Lynx's shape is close to 4:3 on a TV, so this may change after seeing it.
- Drawn a line at a time, as the QL's and C65's are, and only lines whose video RAM has changed.

### 3.4 Keyboard and joysticks (lynx_keyboard.c)

- The matrix is read with `IN` from a port whose high address byte (B) is the row *(check : port $80, rows 0-9)*. PC keys to the matrix by position. The Lynx's own keys : ESCAPE, CONTROL, LOCK, DELETE, the cursor keys.
- **The Lynx Joystick Interface** (the expansion pack, `documents/manuals/lynx-joystick-interface-text.pdf`) : two read only ports, $7A (joystick 1) and $7B (joystick 2) : A6-A0 = 111 1010 / 111 1011, A7 any *(check : the ★ in its table ; and whether ports at other addresses alias it, from the schematic)*. Bit 0 up, 1 down, 2 left, 3 right, 5 fire ; 4, 6, 7 spare. Each is a 9-pin D : pins 1-7 and 9 are bits 0-6 and 7, pin 8 ground, pulled up (2K2) into an LS244, so a pressed switch reads 0 *(check the sense)*. Gamepad 1 and 2 (and the numeric keypad, as joystick 1) drive it. It is fitted by default, and can be taken out in the menu, `lynx.cfg` and `-nojoystick` (a write to its ports puts data on the bus, so with nothing fitted they read $FF).
- Games that use the keys instead : the gamepad can also press the cursor keys and SPACE, chosen in the menu.
- Typing (`-type`, `control.py type`) presses keys in the matrix, held for long enough for the ROM to see them, as the C65's typing did.

### 3.5 Sound (lynx_sound.c)

- A 6 bit DAC written by `OUT` *(check : port $84)*. BEEP and SOUND are the ROM toggling it. Samples are made by taking the DAC's value at each sample time (from the Z80's T-states), into the sound part, as the QL's beeper is.
- The cassette output goes to the speaker too *(check)*.

### 3.6 Tapes (lynx_tape.c)

The Lynx has no disk as standard : programs come on tape. The way the C65 traps the Kernal's serial routines :

- The ROM's tape load and save routines are trapped (by the PC reaching them), and done in C from a tape image file on the SD card. `LOAD "NAME"` and `MLOAD` work, quickly.
- The format : the `.tap` files PALE and Jynx share (the same format), which the archives use : `"NAME"`, `B` or `M`, the length, the data *(check : the rest of each kind's layout)*. `maketap.py` makes them.
- A tape image can be chosen in the menu, or with `-tape` ; `-load` loads a program as the ROM would and `-run` runs it.
- Real tape audio : not in the emulator. `wav2tap.py` turns a recording (`.wav`) into a `.tap` on the PC : it finds the pulses, decodes the Lynx's tape encoding *(check : from the ROM's tape routines and the manual ; the speeds `TAPE 0`-`TAPE 5`)* and writes the files it finds. Tested by making `.wav`s from `.tap`s (`tap2wav.py`, the encoding the other way) and reading them back, then on real recordings.
- Disks : section 3.7.

### 3.7 Disks (96K) (lynx_disk.c)

*(check all of this, in MAME, Jynx and the DOS ROM's disassembly)* :

- The disk interface : a WD1793 (or 1770 family) floppy controller and a drive select latch on I/O ports *(check)*, and the Lynx DOS 1.0 ROM (`roms/lynxdos-1.0-e000.rom`) at $E000. `XROM` starts it ; then `EXT DIR`, `EXT LOAD "name"`, `EXT MLOAD "name"` (MAME's notes). An option to type `XROM` at start up, so disks are ready.
- The controller emulated at the command level (restore, seek, step, read / write sector, read address, write track for formatting), with the status register and the DRQ / INTRQ lines as DOS polls them : not cycle exact, as the Enterprise's WD1770 isn't. Its code is written here : the Enterprise's is a reference for the shape, MAME and Jynx for the facts only.
- The disk images : the `.LDF` format the archives and Jynx use *(check : its header, sides, tracks, sectors and sector size)* ; a raw sector image if that is all it is. Two drives. What is written goes into the image file at once, as the C65's D81s.
- Chosen in the menu and `lynx.cfg`, and with `-disk` / `-disk1` ; on the 48K the DOS ROM and the controller are not there.
- `MAME`'s `camplynx_flop.xml` lists the disks there are, to test with.

### 3.8 The rest

- **The model** : 48K or 96K, chosen in the menu (it resets), kept in `lynx.cfg`, `-48k` / `-96k`. On the 48K, the ROM set : 1 (the default) or 2, in the menu, `lynx.cfg`, `-set1` / `-set2`. All the ROMs built in.
- **Interrupts** : *(check)* whether the Lynx's ROM uses an interrupt at all (the 6845's cursor output is said to be used as one). If it is, from the 6845's timing.
- **"Ready"** : BASIC waiting for a line (found from the ROM : the PC in its line input routine, or a flag in its variables).
- **The screen as text** : the Lynx draws characters as bitmaps, so `lynx_screen.c` matches the screen against the ROM's font (as the QL's does).
- **The menu** (F12, over the Lynx's screen, the Lynx stops while it is open) : the model, the tape, speed, reset, the commit bottom right.
- **The debugger** (F10, always in the `lynx` app) : the Z80's registers, disassembly, memory, the banks, step, step over, breakpoint, reset.
- **Speed** : 4MHz (the Lynx's own) or flat out (`-fast`, the menu). Start up runs flat out until BASIC is ready.
- **Not done** (to go in limits.md) : the 128K, disks on the 48K, the printer, the light pen, real tape hardware, `.wav` tapes (converted with `wav2tap.py` instead).

## 4. The ROMs

In `roms/`, identified and renamed : `documents/library/roms.md` has each one, its original name and checksum. Two 48K sets (16K each), the 96K's 20K, and Lynx DOS 1.0. They are made into C by `bin2c.py` and built in. The 48K uses set 1 by default ; set 2 can be chosen (section 7). A ROM file on the SD card, or `-rom`, replaces the built in one, as `c65.rom` does.

## 5. The order of work

Each step ends with something that can be seen and checked, and goes in as its own pull request.

**The 96K throughout** : the 96K is worked on last (steps 10 and 11), but every step before it is written for both models : the memory map and banks with the 96K's extra RAM and its ROM at $4000 in mind, the model and ROM set as a setting from the start, the menu and `lynx.cfg` with room for the 96K's choices (the model, disks), nothing that only works with a 16K ROM or 16K of user RAM. So step 10 adds to what is there, and changes nothing.

1. **The skeleton** : the environment, hardware layer, runtime, scripts copied from c65-emulator, `library` renamed `components`, `hello` and the tests left out ; the Z80 and its debugger from enterprise-plus ; a `lynx` app that runs a test program on the Z80. Builds for the PC and the board.
2. **Finding out** : the hardware facts marked *(check)*, from the schematic, the manuals, MAME's source and the ROMs' disassembly, into `documents/hardware.md` (begun 16th December) : for both models.
3. **The machine, booting (48K)** : memory, banks, the 6845, video. The Lynx's start up screen.
4. **The keyboard** : BASIC's prompt ; `PRINT 1+1` typed on the PC's keyboard.
5. **control.py** : type, screen (the font matching), ready, peek, poke, registers, reset, pause. The headless test of section 6.
6. **Tapes** : the trap, `.tap` images, `-tape`, `-load`, `-run`, `maketap.py`, `wav2tap.py` (and `tap2wav.py` to test it), `control.py` copying files.
7. **The menu** (F12), `lynx.cfg`.
8. **Sound** : the DAC. **Joysticks** : the Joystick Interface pack (section 3.4), gamepads and the keypad.
9. **Timing** : the video RAM wait, so the Lynx runs at its own speed ; flat out measured on the board and the PC.
10. **The 96K** : its ROMs, its memory and banks, the model in the menu and `-96k`.
11. **Disks (96K)** : the DOS ROM, the controller, `.LDF` images, `-disk`. `XROM`, then `EXT DIR`, `EXT LOAD`, `EXT SAVE` from a disk (section 3.7).
12. **The documents** : README, system.info, gettingstarted, limits, install, library/*.md, scripts/*.md.

## 6. Testing

As the QL's :

```
(timeout 60 build/lynx -headless -control > log 2>&1 &)
C="python3 source/scripts/control.py -r"
$C ready -w
$C type 'print 1+1\n' -w ; $C screen
pkill -x lynx
```

- Boot to BASIC with both models, headless, before each pull request.
- A set of BASIC test programs (arithmetic, strings, graphics, tape load and save), run by a script, checking the screen.
- ZEXDOC / ZEXALL after any change to the Z80.
- Anything touching start up or memory : flashed to the board, checked it boots.

## 7. Decisions

Made :

1. **The base** : c65-emulator's hardware layer, runtime and tools ; `source/components` ; no `hello` or test apps.
2. **The CPU** : the enterprise-plus Z80, not a new one.
3. **The models** : 48K and 96K. Not the 128K.
4. **Other emulators** : MAME (`camplynx.cpp`) and Jynx are used for information about the hardware and the ROMs only. None of their code is copied or adapted : everything is written here, as the QL's beeper was. The project's licence (GPL, from the C65's) is kept.
5. **The ROMs** : in the repository, and built in (section 4).
6. **Disks** : on the 96K, with Lynx DOS 1.0 (section 3.7, step 11).
7. **Tape audio** : no `.wav` in the emulator ; `wav2tap.py` converts recordings to `.tap` (section 3.6).
8. **References** : `documents/library/references.md`. The 48K / 96K schematic (`documents/schematic96k`, KiCad, Issue 4) for the memory, banks and ports ; the manuals in `documents/manuals` ; MAME and Jynx for information only. The 128K's circuit diagram only where the 48K / 96K's says nothing.
9. **The 48K's ROM** : set 1 (`L014`, MAME's default too) by default ; set 2 (`Davis`) chosen in the menu, `lynx.cfg` or `-set1` / `-set2`. Both built in.
10. **Tapes** : `.tap`, the one format PALE and Jynx both use, and the archives' (`tapes/`) : the name in quotes, `B` (BASIC) or `M` (machine code), the length, the data ; more than one file can follow in one image.

Still open :

- Nothing at present.

