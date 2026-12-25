# Plans

## Following the reference design (25th December 2026)

The owner asked for each system to be brought up to `common/reference.md`.

- [x] The layout, the build, and the shared parts
- [x] The ROMs as files on the SD card
- [x] The Z80 compared with the other systems' : the Aquarius+'s is used
- [x] Print Screen, Scroll Lock, Ctrl-F12 and Ctrl-Escape
- [x] The menu, settings and options
- [x] `control.py`, and the compliance checks on it
- [x] The documents, `NOTICE`, and GitHub's build
- [x] 121 programs compared, before and after, on the PC
- [x] Built for the board
- [ ] Tried on the board, and its speed measured

### Put off till later

- **The ROMs, tapes and manuals** came out of the whole history on 25th December 2026. Nothing else is put off.

---

What follows is the first plan, from 16th December 2026. All its steps are done but 11. Names of files and keys in it are those of the time, and decisions 5 (the ROMs in the repository) and 1 (the C65's framework) have been changed since.

## Camputers Lynx Emulator : the plan

Written 16th December 2026. A plan for a Camputers Lynx emulator, the 48K and 96K models, on the Olimex ESP32-P4-PC board, with the same code on a PC (SDL3). It is built the way `/aux/claude/c65-emulator` is, with the Z80 from `/aux/claude/old/enterprise-plus`.

The hardware facts were first written from memory, then checked against the 48K / 96K schematic, the manuals, MAME's `camplynx.cpp` and the ROMs' disassembly (for information only : no code from MAME or Jynx is copied, section 6). What was found is in `documents/hardware.md`, with what is still open in its section 7.

### 1. What it is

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

### 2. The parts

```
source/components/
    common display usb keyboard hid sound storage     (from the C65 emulator)
    z80             The Z80, its disassembler, debugger/   (from enterprise-plus)
    control         control.py's server                     (adapted, step 5)
    lynx            The machine :
                      lynx_machine.c    memory, banks, the I/O ports, the Z80 run a line at a time, the model
                      lynx_crtc.c       the MC6845 : registers, the frame's timing, the display address, CURSOR
                      lynx_video.c      the three planes to the display, a line at a time
                      lynx_keyboard.c   PC keys to the Lynx's matrix
                      lynx_joystick.c   the Joystick Interface pack : ports $7A / $7B from the gamepads and keypad
                      lynx_sound.c      the DAC, as sound
                      lynx_traps.c      places in the ROM where the emulator does the work : keys, "ready", tape
                      lynx_tape.c       tape images, as the trapped tape routines see them
                      lynx_screen.c     the screen as text (control.py screen)
                      lynx_config.c     what is chosen, kept in lynx.cfg
                      lynx_menu.c       the menu (F12) and the tape list (F7)
                      lynx_disk.c       the 96K's disk controller and drives, .LDF images (step 11, to write)
source/apps/lynx/   The emulator
source/scripts/     control.py, compliance.py, bin2c.py, z80gen.py, maketap.py, netlist.py,
                    typeset.py, textpdf.py, sch2pdf.py ; wav2tap.py, tap2wav.py (to write)
documents/          hardware.md, plan.md, status.md, library/*.md, manuals/, schematic96k/ ;
                    system.info, limits.md, gettingstarted.md, install.md, scripts/*.md (step 12)
```

The hardware facts are in `documents/hardware.md`, each with its source (the schematic, the manuals, MAME, the ROMs). This section says how the emulator does each part ; `hardware.md` says what the Lynx does.

#### 2.1 The CPU (z80)

The enterprise-plus Z80, as it is. The machine defines `Z80_READ`, `Z80_WRITE`, `Z80_FETCH`, `Z80_IN`, `Z80_OUT` and includes `z80_execute.h`, so memory access is inlined. It passes ZEXDOC and ZEXALL ; the test harness for those is brought over if the core is changed.

Timing (step 9) : a frame is 80384 T-states (314 lines of 256, as BASIC sets the 6845 ; set 2 304). IC71 adds a wait to every opcode fetch while the ROMs are read enabled (`Z80_M1WAIT`), which the ROM's tape rates agree with. The video RAM is reached only with port $80's VSEL ; with ESEL or DSEL set the CPU is held (`/BUSRQ`) until a line's or the frame's blanking window opens (about 15µs and 2.2ms), and with VSEL alone the characters scanned meanwhile are drawn black (grey unless `-black`). Checked by `compliance.py`, not against a real Lynx.

#### 2.2 Memory and banks (lynx_machine.c)

- The bank latch at port $7F (A0-A6 decoded, so $FF too), its read and write enables as `hardware.md` 2.3 has them ; several banks can be written at once. Reads take the ROM, then user RAM, then the video RAM.
- The ROM at $0000 : 16K on the 48K ; 20K on the 96K, the 4K at $4000 mirrored at $5000. On the 48K $4000-$5FFF reads $FF with the ROMs on.
- User RAM : the 48K's is 16K of 4116s, A13 and A15 not decoded, so it is seen four times ; the 96K's is 64K.
- Video RAM : bank 2 (blue, red) and bank 3 (alternate green, green), 16K each, decoded as the 48K's user RAM. Port $80 bits 2 and 3 (active low) choose which the bank latch's video enables reach.
- All of it in internal memory on the board : no PSRAM.

#### 2.3 Video (lynx_crtc.c, lynx_video.c)

- The 6845 at ports $86 (address) and $87 (data), with its timing worked out a line at a time, so a program that moves the screen start or changes the 6845 works.
- The picture : three planes, a pixel from each making 8 colours ; port $80 bit 4 shows the alternate green.
- Output : 1280 x 720, each pixel 4 across and 3 down (squeezed to fit when the 6845 sets more lines than 240), centred.
- Drawn a line at a time, as the QL's and C65's are. Flat out, a picture every 50th of a second.

#### 2.4 Keyboard and joysticks (lynx_keyboard.c, lynx_joystick.c)

- The matrix is read with `IN` from port $80, the row (0-9) on A8-A11. PC keys go to the matrix by position. BREAK (Pause on the PC) is a switch on `/INT`.
- **The Lynx Joystick Interface** : two read only ports, $7A and $7B (A0-A6 decoded). Bit 0 up, 1 down, 2 left, 3 right, 5 fire, a pressed switch reading 0 (the 96K ROM's `JOYSTK` inverts it). Gamepads 1 and 2, and the numeric keypad as joystick 1, drive it. Fitted by default, and can be taken out in the menu and `lynx.cfg` ; with nothing fitted the ports read $FF.
- Games that use the keys instead : gamepad 1 can press the cursor keys and SPACE (`-padkeys`, the menu).
- Typing (`-type`, `control.py type`) presses keys through the ROM's key routine (trapped at $09BD).

#### 2.5 Sound (lynx_sound.c)

- The 6 bit DAC at port $84 (bits 0-5). BEEP and the 96K's sound effects are the ROM writing it. The DAC's level is averaged over each sample time (from the Z80's T-states), through a high pass filter, into the sound part. No sound while running flat out.
- Port $80 bit 0 switches the speaker amplifier on (the ROM sets it around each sound) ; not emulated, the DAC is always heard. With the cassette on (port $80 bit 1) the DAC goes to the tape and is not heard.
- Bit 7 of a write to $84 makes an NMI ; no ROM sets it.

#### 2.6 Tapes (lynx_tape.c, lynx_traps.c)

- The ROM's tape routines are trapped (by the PC reaching them : sync, byte in, bit in, leader, byte out, stop, and the four load calls) and done in C from a `.tap` image on the SD card. `LOAD`, `MLOAD` and `SAVE` work, quickly. Programs' own loaders that read bits through the ROM ($0CD4) work too.
- The ROM switches the tape with the 6845's R12 : bit 5 (MA13) on to read, bit 4 (MA12) on to write ; port $80 bit 1 is the motor relay. The trap at $0B65 selects R12 as the ROM does.
- The format : the `.tap` files PALE and Jynx share, which `tapes/` holds. `maketap.py` makes them.
- A tape is chosen in the tape list (F7), the menu, `lynx.cfg` or `-load` (`-run` runs it).
- Real tape audio : not in the emulator. `tap2wav.py` makes the sound the ROM would SAVE a `.tap` as, at any TAPE speed ; `wav2tap.py` reads a recording back, at any speed, either way up, following the tape's speed. Tested by round trips of every tape in `tapes/`, plain and made to sound like a cassette (band limited, wow and flutter, hiss, hum, 8 bit, 22kHz) ; not yet on a real recording (there is none). Under heavy noise a block's last bit, timed from its first half only, can be lost.

#### 2.7 Disks (96K) (lynx_disk.c, step 11)

- The DOS expansion pack : an FD1793 at ports $50-$57 (reads $50-$53, writes $54-$57), the drive control latch at $58 (drive, side, motor, the DOS ROM in or out), and the Lynx DOS 1.0 ROM (`roms/lynxdos-1.0-e000.rom`) at $E000 (`hardware.md` 3.6). `XROM` starts it ; then `EXT DIR`, `EXT LOAD "name"`, `EXT MLOAD "name"`. An option to type `XROM` at start up.
- The controller emulated at the command level (restore, seek, step, read / write sector, read address, write track), with the status register and DRQ / INTRQ as DOS polls them : not cycle exact. Written here : MAME and Jynx for the facts only.
- The disks : 5.25", 40 tracks single sided (200K) or 80 double sided (800K), 10 sectors of 512 bytes a track (the DOS manual). The `.LDF` image : the sectors one after another, no header, the size saying which disk (`hardware.md` 3.6). Two drives ; writes go into the image at once.
- Chosen in the menu and `lynx.cfg`, and with `-disk` / `-disk1` ; on the 48K there is no disk pack.
- MAME's `camplynx_flop.xml` lists the disks there are, to test with.

#### 2.8 The rest

- **The model** : 48K or 96K, in the menu (it resets), `lynx.cfg`, `-48k` / `-96k`. On the 48K, ROM set 1 (the default) or 2 : the menu, `lynx.cfg`, `-set1` / `-set2`. All the ROMs built in ; `-rom` replaces the one from $0000.
- **Interrupts** : the 6845's CURSOR output drives `/INT`, once a frame where BASIC puts the cursor, for about 5 T-states. BASIC runs with interrupts off.
- **"Ready"** : BASIC waiting for a line, found by traps in the ROM's line input ($16E5, $16F0).
- **The screen as text** : `lynx_screen.c` matches the picture against the ROM's font.
- **The menu** (F12, over the Lynx's screen, the Lynx stops while it is open) : the tape, the model (and the 48K's ROM set), speed, the joystick pack, the pad keys, the blanking colour, reset, the commit bottom right. F7 is the tape list.
- **The debugger** (F10, always in the `lynx` app ; `-debug` starts in it) : the Z80's registers, disassembly, memory, the banks, the DAC, step, step over, breakpoint, reset.
- **Speed** : the Lynx's own or flat out (`-fast`, the menu). Start up runs flat out until BASIC is ready, so the ROM's start up beep is not heard.
- **Not done** (to go in limits.md) : the 128K ; disks on the 48K ; the IM6402 UART at $82 / $84 (the 96K's serial printer : $84 reads $FF, so its routine does not wait) ; the parallel printer ; the light pen ; port $80 bit 0's speaker switch ; real tape hardware ; `.wav` tapes (converted with `wav2tap.py` instead).

### 3. The ROMs

In `roms/`, identified and renamed : `documents/library/roms.md` has each one, its original name and checksum. Two 48K sets (16K each), the 96K's 20K, and Lynx DOS 1.0. They are made into C by `bin2c.py` and built in. The 48K uses set 1 by default ; set 2 can be chosen (section 6). A ROM file on the SD card, or `-rom`, replaces the built in one, as `c65.rom` does.

### 4. The order of work

Each step ends with something that can be seen and checked, and goes in as its own pull request.

The working rules are c65-emulator's : the file header style, the commit message style, documents updated when what the user sees changes, each step its own pull request.

**The 96K throughout** : every step is written for both models, so the 96K (step 10) came with steps 3 to 9 ; only its disks (step 11) are left.

The steps done have their names in bold italic.

1. ***The skeleton*** : the environment, hardware layer, runtime, scripts copied from c65-emulator, `library` renamed `components`, `hello` and the tests left out ; the Z80 and its debugger from enterprise-plus ; a `lynx` app that runs a test program on the Z80. Builds for the PC and the board.
2. ***Finding out*** : the hardware facts marked *(check)*, from the schematic, the manuals, MAME's source and the ROMs' disassembly, into `documents/hardware.md` : for both models.
3. ***The machine, booting (48K)*** : memory, banks, the 6845, video. The Lynx's start up screen.
4. ***The keyboard*** : BASIC's prompt ; `PRINT 1+1` typed on the PC's keyboard.
5. ***control.py*** : type, screen (the font matching), ready, peek, poke, registers, reset, pause. The headless test of section 5.
6. ***Tapes*** : the trap, `.tap` images, `-load`, `-run`, `maketap.py`, `wav2tap.py` (and `tap2wav.py` to test it), `control.py` copying files.
7. ***The menu*** (F12), `lynx.cfg`.
8. ***Sound*** : the DAC. ***Joysticks*** : the Joystick Interface pack (section 2.4), gamepads and the keypad.
9. ***Timing*** : the opcode fetch wait and the video RAM windows (section 2.1), so the Lynx runs at its own speed ; flat out measured on the board and the PC.
10. ***The 96K*** : its ROMs, its memory and banks, the model in the menu and `-96k`.
11. **Disks (96K)** : the DOS ROM, the controller, `.LDF` images, `-disk`. `XROM`, then `EXT DIR`, `EXT LOAD`, `EXT SAVE` from a disk (section 2.7).
12. **The documents** : README, system.info, gettingstarted, limits, install, library/*.md, scripts/*.md.

### 5. Testing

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

### 6. Decisions

Made :

1. **The base** : c65-emulator's hardware layer, runtime and tools ; `source/components` ; no `hello` or test apps.
2. **The CPU** : the enterprise-plus Z80, not a new one.
3. **The models** : 48K and 96K. Not the 128K.
4. **Other emulators** : MAME (`camplynx.cpp`) and Jynx are used for information about the hardware and the ROMs only. None of their code is copied or adapted : everything is written here, as the QL's beeper was. The project's licence is MIT (`LICENSE`), not the C65's GPL. The LT8912B driver (Apache 2.0) and the debugger's font (MIT) keep their own licences.
5. **The ROMs** : in the repository, and built in (section 3).
6. **Disks** : on the 96K, with Lynx DOS 1.0 (section 2.7, step 11).
7. **Tape audio** : no `.wav` in the emulator ; `wav2tap.py` converts recordings to `.tap` (section 2.6).
8. **References** : `documents/library/references.md`. The 48K / 96K schematic (`documents/schematic96k`, KiCad, Issue 4) for the memory, banks and ports ; the manuals in `documents/manuals` ; MAME and Jynx for information only. The 128K's circuit diagram only where the 48K / 96K's says nothing.
9. **The 48K's ROM** : set 1 (`L014`, MAME's default too) by default ; set 2 (`Davis`) chosen in the menu, `lynx.cfg` or `-set1` / `-set2`. Both built in.
10. **Tapes** : `.tap`, the one format PALE and Jynx both use, and the archives' (`tapes/`) : the name in quotes, `B` (BASIC) or `M` (machine code), the length, the data ; more than one file can follow in one image.

Still open :

- Nothing at present.
