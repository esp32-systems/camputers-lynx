# Camputers Lynx 48K and 96K : hardware reference

What the emulator has to reproduce. Each fact is marked with where it comes from:

- **S** : the 48/96K Issue 4 schematic (`documents/schematic96k`, drawn in `documents/library/lynx96-schematic.pdf`, and read with `source/scripts/netlist.py`). The netlist names the power pins wrongly (+5V shows as GND); that is the tool, not the board.
- **M** : the manuals in `documents/manuals` (96K, DOS, joystick, Forth) and the 48K manual
- **E** : MAME's `camplynx` driver, read for information only (no code is taken)
- **R** : the ROMs themselves (`documents/library/roms.md`)

**R** : read from the ROMs, or seen running them.

*(check)* marks what the sources leave open, or where they disagree. It will be settled by running the ROMs.

The 128K is a different machine (other ports, other banking), and is not covered.

## 1. Overview

| | 48K | 96K |
| --- | --- | --- |
| Clocks | a 24MHz crystal (XTL1); 12MHz (VCLK), halved by IC9 to the 6MHz dot clock; 8MHz (24 / 3, IC4) for the bus; 4MHz for the Z80 and the 6845's E; 750kHz character clock (CCLK, the dot clock / 8, IC9) **S** | the same |
| CPU | Z80A, 4MHz **S E**. A wait state generator (IC71) adds a wait to M1 cycles while bank 0 is read; jumper J2 ("wait fix") disables it **S**. The ROM's TAPE rates agree with one wait in each opcode fetch **R** | the same |
| Video | MC6845 CRTC, 750kHz character clock (6MHz / 8) **S**; three 1 bit planes (blue, red, green), 256 x 248 **E M** | the same |
| ROM | 16K BASIC at $0000-$3FFF | 16K BASIC (version 2.0) + 4K extension at $4000 (a 2732 in the third socket) **M** |
| User RAM | 16K *(check)* | 64K (bank 1) **M** |
| Video RAM | 32K : two banks of 16K **M** | the same |
| Sound | 6 bit DAC, port $84 **S E** | the same |
| Tape | through the DAC and keyboard row 0 bit 0 **E** | the same |
| Disks | no | through the DOS expansion pack: FD1793, DOS ROM at $E000 **E M** |

## 2. Memory

### 2.1 Banks

The Z80's 64K is shared by five banks. Reads and writes are enabled separately: a write can go to several banks at once, and a read comes from one of them **E**.

| Bank | What | Size |
| --- | --- | --- |
| 0 | the ROMs | 16K (48K) or 20K (96K), with the DOS ROM at $E000 when it is in |
| 1 | user RAM | 16K on the 48K *(check)*; 64K on the 96K |
| 2 | video : blue and red | 16K |
| 3 | video : alternate green and green | 16K |
| 4 | expansion RAM | not fitted |

The 96K's map, from its manual **M** :

| Address | Bank 0 | Bank 1 | Bank 2 | Bank 3 |
| --- | --- | --- | --- | --- |
| $0000-$1FFF | ROM I (A) | user RAM | (A) | (A) |
| $2000-$3FFF | ROM II (A) | user RAM | (A) | (A) |
| $4000-$5FFF | extension ROM, 4K (B) | user RAM | (B) | (B) |
| $6000-$7FFF | (B) | user RAM | (B) | (B) |
| $8000-$9FFF | (A) | user RAM | (A) | (A) |
| $A000-$BFFF | (A) | user RAM | **blue** (A) | **alternate green** (A) |
| $C000-$DFFF | (B) | user RAM | **red** (B) | **green** (B) |
| $E000-$FFFF | external ROM (B) | user RAM | (B) | (B) |

(A) and (B) are the two 8K halves of a 16K bank. Each appears at four addresses, because A13 and A15 are not decoded: (A) is wherever A14 = 0, and (B) is wherever A14 = 1 **M E**. The 48K's bank 1 is probably decoded in the same way, as one 16K. Its stack starts at $9FF8, and the 96K BASIC tells the two models apart by whether $9FF8 and $BFF8 are distinct **M** *(check on the schematic)*.

When bank 0 is read, the ROMs answer at $0000-$3FFF (and $4000-$5FFF on the 96K); elsewhere bank 0 is empty and reads $FF. On the 48K $4000-$5FFF reads $FF too, not RAM : all three ROM selects keep the RAM's `/CAS` off while the ROMs are read enabled **S**, and the ROM calls an extension at $4000 if its first byte is 0 **R**. The DOS ROM answers at $E000-$FFFF **E**.

### 2.2 The ROM decoder (IC72, 74LS138) **S**

It is enabled by MREQ, and not during a refresh (E3 is RFSH); E2 comes from IC73, an OR with `/RD` (its other input is unconnected in the netlist *(check)*). The ROMs' `/OE` is `/RDEN0` straight from the bank latch, so the ROMs answer only when bank 0 is read-enabled **S**. A13-A15 choose the 8K block:

| Address | Select | Chip |
| --- | --- | --- |
| $0000-$1FFF | CS-I | IC46, ROM I |
| $2000-$3FFF | CS-II | IC45, ROM II |
| $4000-$5FFF | CS-III | IC44, the 96K's extension ROM (a 2732, 4K, so it is mirrored at $5000) |
| $C000-$DFFF | XROM-I | expansion port |
| $E000-$FFFF | XROM-II | expansion port (the DOS ROM) |

### 2.3 The bank port : $7F (write) **S E**

The bank latch is IC54 (74LS273). IC63, a 74LS30 NAND, decodes A0-A6 all 1, and IC74 (a NOR) clocks the latch when that and `/IORQ` are both low **S**. A7 is not decoded, so the port also answers at $FF; A8-A15 are not decoded either. Neither `/RD` nor `/WR` takes part, so an `IN` from $7F would clock the latch too, with whatever is on the bus *(check; software would not do it)*. The latch takes RD7 into D0 and so on in a jumbled order, but each signal ends up on the bit below; RD is D (section 3.2).

| Bit | Signal **S** | Meaning **E** |
| --- | --- | --- |
| 0 | WREN1 | write to bank 1 : **active low** (ORed with `/EWR` into `/BANK1WR`) **S** |
| 1 | WREN2 | write to bank 2 (into a NAND with WR2, so active high) **S** |
| 2 | WREN3 | write to bank 3 (the same, with WR3) **S** |
| 3 | WREN4 | write to bank 4 (to the expansion plugs, pin 36) |
| 4 | RDEN0 | read bank 0 (the ROMs) : **active low** (it is the ROMs' `/OE`) **S** |
| 5 | RDEN1 | read bank 1 (user RAM) : **active low** (ORed with `/TCAS` into `/BANK1CAS`) **S** |
| 6 | RDEN2 | read bank 2 or 3 (video) (into a NAND, so active high) **S** |
| 7 | RDEN4 | read bank 4 (to the expansion plugs, pin 37) |

So $00 means: read the ROMs, write to user RAM. MAME starts with $00 **E**. On the schematic the latch's `/MR` is not connected, so at power-up it holds whatever it comes up with until the ROM writes it *(check: the ROM must write $7F early; the emulator can start at $00)* **S**.

Bits 1 and 2 (the video writes) and bit 6 (the video read) are qualified by bits 2 and 3 of port $80 (BANK2SEL and BANK3SEL), which choose bank 2 or bank 3 or both **E**. Several banks may be written at once, which BASIC uses to clear the screen's planes together.

A read takes the first of these that is enabled *(check : this order is MAME's)* :

1. ROM, where there is ROM: $0000-$3FFF, or $0000-$5FFF on the 96K. Elsewhere bank 1 is read.
2. User RAM.
3. Video RAM, bank 2 or 3 as port $80 chooses.
4. Bank 4.

## 3. I/O ports

The Z80 puts B on A8-A15 during `IN A,(C)` and `OUT (C),A`, and A during `IN A,(n)`. The Lynx uses A8-A11 as the keyboard row **E**.

### 3.1 The main decoder (IC47, 74LS138) **S**

It is enabled by `/IORQ`, A7 = 1 (E3) and A6 = 0 (E2). Its inputs are A1, A2 and `/URD`, so the outputs are: 0-3 reading $80, $82, $84, $86; 4-7 writing them **S**. A0 is not decoded, so each port is a pair: $80 and $81, and so on. A3-A5 are not decoded either, so $80-$87 repeat through $80-$BF *(as far as the decoder goes)*.

| Port | Read | Write |
| --- | --- | --- |
| $80 | keyboard (KEYBOARDEN: IC29, a 74LS244) | the video latch (VIDEOLATCH: IC24, a 74LS273) |
| $82 | RU1: only into the data bus buffer's enable (IC48); no device on the board | WU1: no device on the board |
| $84 | RU2: the same | DALATCH: IC14, a 74LS174, the DAC; and bit 7 makes an NMI (section 3.4) |
| $86 | nothing (RS = A0 = 0: a 6845 has no status register to read) | 6845 address register |
| $87 | 6845 register | 6845 register write |

The 6845's `/CS` is `/CRTCSEL`, IC49 ANDing the decoder's outputs 3 and 7 (reading or writing $86), and its RS is A0, so $86 and $87 are its two registers **S**, as MAME has them **E**. Its E is the 4MHz clock, its CLK the 750kHz character clock.

### 3.2 The video latch : $80 (write) **S E**

| Bit | Signal **S** | Meaning **E** |
| --- | --- | --- |
| 0 | (latch Q7, not connected) **S** | unused |
| 1 | latch Q6, to IC3 (74LS06) | cassette: the motor relay, and a tape read through keyboard row 0 bit 0; DAC output goes to tape |
| 2 | BANK2SEL | 0 : port $7F's video bank includes bank 2 (blue, red). Active low : IC41 ORs it with the `/CAS` **S** |
| 3 | BANK3SEL | 0 : the same, for bank 3 (green, alternate green) **S** |
| 4 | KSEL | display the alternate green plane in place of green |
| 5 | VSEL | give the CPU the video RAM, which blanks the picture while the CPU has it (section 4.1) **S** |
| 6 | ESEL | hold the CPU (`/BUSRQ`) except in each line's blanking (section 4.1) **S** |
| 7 | DSEL | hold the CPU (`/BUSRQ`) except in the frame's blanking (section 4.1) **S** |

The latch (IC24, a 74LS273) takes its inputs in reverse order: latch D0 is RD7, D7 is RD0 **S**. Taking RD as the CPU's D unchanged, the names line up with MAME's meanings for bits 1 to 4 **E**, so the table is in CPU bit order. The latch is cleared by `/RESET`, so all the bits are 0 at reset.

### 3.3 The keyboard : $80 (read) **E S**

Read port $80 with the row on A8-A11 (rows 0-9; `IN A,(C)` with B = row). The row's keys come back **active low** (0 = pressed). IC29 buffers the keyboard's eight lines (KBD0-7) onto the data bus, bit for bit **S**. The row lines KBA0-3 go to the keyboard plug (PL1); their source, A8-A11, is MAME's **E** *(the netlist shows them only on the plug)*.

| Row | Bit 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | SHIFT | ESCAPE | down | up | | | | 1 |
| 1 | | | C | D | X | E | 4 | 3 |
| 2 | | CONTROL | A | S | Z | W | Q | 2 |
| 3 | | | F | G | V | T | R | 5 |
| 4 | | | B | N | space | H | Y | 6 |
| 5 | | | J | | M | U | 8 | 7 |
| 6 | | | K | | , | O | I | 9 |
| 7 | | | ; | | . | L | P | 0 |
| 8 | | | : | | / | [ | @ | - |
| 9 | | | right | END | RETURN | left | ] | DELETE |

When the cassette is on (port $80 bit 1), row 0 bit 0 is the tape input **E**. The keyboard plug's pin 6 is `/INT`, so a key on the keyboard (BREAK, a switch that is not in the matrix; ESCAPE is, in row 0) pulls the Z80's `/INT` directly **S**: INT, not NMI. Row 0 bit 0 is shared with the tape input through an open-collector inverter (IC3) **S**.

### 3.4 Sound : $84 (write) **S E**

A 6 bit DAC: bits 0-5 are latched by IC14 (74LS174, cleared at reset) into a binary weighted resistor ladder, bit 0 2.4M, 1 1.2M, 2 620K, 3 300K, 4 150K, 5 75K, into an amplifier (IC1) **S**. The DAC's output also goes to the light pen socket's pin 2.

Bit 7 of the same write is latched by IC53 (a 74LS74, D = RD7, clocked by DALATCH, reset by the next `/M1`) and drives `/NMI` through IC75 **S**. So an `OUT` to $84 with bit 7 set makes one NMI. *(Check how the ROM uses it, and that it never sets bit 7 by accident when it writes sound.)* With the cassette on, the output goes to the tape, where bit 5 is enough to make the signal **E**; otherwise it goes to the speaker. BASIC's `BEEP` and the 96K's sound effects work it from software.

### 3.5 The Joystick Interface pack : $7A and $7B (read) **M**

Ports $7A (left, `JOYSTK(0)`) and $7B (right, `JOYSTK(1)`). The pack decodes A0-A6; whether A7 is decoded is starred in its manual (it is not). Each switch has a 2K2 pull-up into a 74LS244, so the bits are **active low** *(check against the ROM's `JOYSTK`)*.

| Bit | |
| --- | --- |
| 0 | up |
| 1 | down |
| 2 | left |
| 3 | right |
| 5 | fire |

`JOYSTK(n)` returns the position, plus 256 when fire is pressed **M**.

### 3.6 Disks (96K, the DOS expansion pack) **E M**

| Port | |
| --- | --- |
| $50-$53 | FD1793 read: status, track, sector, data |
| $54-$57 | FD1793 write: command, track, sector, data |
| $58 | write: drive control |

Port $58:

| Bit | |
| --- | --- |
| 0-1 | drive select (A-D) |
| 2 | side |
| 3 | motor on |
| 4 | the DOS ROM at $E000: in or out |
| 6 | write precompensation off |
| 7 | 125ns or 250ns (the data rate) |

The FD1793's clock is 1MHz (24MHz / 24) **E**. `XROM` jumps to $E000; the DOS copies itself into RAM and switches its ROM out **M**. The disks are 5.25" double density, 40 track single sided (200K, 800 blocks of 256 bytes) or 80 track double sided (800K) **M**. A track holds 10 sectors (5K bytes, so 512 byte sectors) **M**. The file and directory formats are in `dos.pdf`, chapter 6.

## 4. Video

The MC6845 makes the timing and the addresses; the three planes give the colour **E**.

- One byte gives 8 pixels, bit 7 on the left. Each pixel's colour is blue (bank 2 A), red (bank 2 B) and green (bank 3 B, or bank 3 A when port $80 bit 4 is set). BASIC's colour numbers (`INK`, `PAPER`) are blue x 1 + red x 2 + green x 4: 0 black, 1 blue, 2 red, 3 magenta, 4 green, 5 cyan, 6 yellow, 7 white **M**. (MAME numbers its palette differently, blue x 4 + green x 2 + red **E**.) `PROTECT` stops BASIC writing a plane, and makes it faster **M**.
- 32 bytes make a line of 256 pixels. Each plane is 8K, so 256 lines would fit; BASIC sets up 248.
- The address of a byte is (MA x 4 + RA x 32 + column) AND $1FFF, where MA is the 6845's memory address and RA its row address **E**. With 4 lines to a character row (R9 = 3) and 32 characters across (R1 = 32), each character row is 128 bytes.
- The interrupt: the 6845's CURSOR output drives `/INT` through IC3 (an open-collector inverter) **S**. MAME uses VSYNC instead **E**. BASIC puts the cursor on the last character of the last displayed line **R**, so there is one a frame. It lasts one character, 1.33µs or about 5 T-states, and the Z80 only looks at `/INT` at the end of each instruction, so a program of longer instructions misses some (HALT does not). BASIC itself runs with interrupts off **R**. The interrupt is held for as long as CURSOR is high; nothing acknowledges it **S**. VSYNC goes only to the sync mixer (IC82).
- CPU access to the video RAM is limited: see section 4.1.

The 6845's registers, as BASIC sets them **R** :

| | R0 | R1 | R2 | R3 | R4 | R5 | R6 | R7 | R9 | R10 | R11 | R12-13 | R14-15 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 48K set 1, 96K | 47 | 32 | 38 | 51 | 77 | 2 | 63 | 68 | 3 | 3 | 3 | 0 | 2015 |
| 48K set 2 | 47 | 32 | 38 | 3 | 70 | 20 | 63 | 68 | 3 | 3 | 3 | 0 | 2015 |

A character is 16/3 T-states, so a line (48 characters) is 64µs, 256 T-states. A frame is 314 lines (set 2 : 304), 49.8Hz (51.4Hz), of which 252 are displayed.

### 4.1 CPU access to the video RAM **S**

The video RAM and the CPU do not share it cycle by cycle. The video timing owns the video RAM; the CPU can have it only when port $80 bit 5 (VSEL) gives it to the CPU, and the picture is lost while the CPU has it. Bits 6 and 7 (ESEL, DSEL) let the hardware confine the CPU to the blanking periods, so the picture is not disturbed. From the schematic (the RAM Signalling and Video Timing sheets) :

- **The strobes.** Bank 2's RAMs (IC33-IC40, 4116s; bank 3 is on the VIDEORAM plug PL4) take `/RAS` from `/VRAS` and `/CAS` from `/VCASII` (bank 3: `/VCASI`), each ORed with BANK2SEL / BANK3SEL (IC41). Normally the video timing drives `/VRAS` (IC7, a 74LS26, gated by VCLR) and `/VCASI`, `/VCASII` (IC75). The CPU's `/RAS`, `/TCAS` and the write strobe (BUNGLE) reach the video RAM only through IC51, a 74LS243 transceiver, and its CPU-to-video direction is enabled only while VCLR is low.
- **VCLR** is a flip-flop (IC76) that copies VRESET at a character clock (IC9). VRESET is NAND(VSEL, ENVDMA); ENVDMA is NAND(DSEL or ESEL, BUSAK), so ENVDMA is low only when the CPU is held off the bus. So VCLR goes low (CPU owns the video RAM) when **VSEL is set and the CPU is running**.
- **While VCLR is low**, the video's `/VRAS` is gated off and the pixel latches (IC56, IC78, IC80, 74LS273s) are held clear, so the display shows black there, and VRESET holds the video fetch flip-flops (IC19, IC22) reset.
- **`/BUSRQ`** (IC52, a 74LS12, open collector) is NAND(DSEL or ESEL, IC5a `/Q`, IC5b `/Q`). IC5 is a 4538 dual monostable. Half A is triggered by the 6845's CURSOR output falling and held reset unless DSEL is set, and its period is R52 x C4 = 22K x 100nF, about **2.2ms**: a frame's blanking. Half B is triggered by DE (the 6845's display enable) falling, and held reset unless ESEL is set, and its period is R17 x C7 = 6K8 x 2n2, about **15µs**: a line's blanking. So with DSEL or ESEL set, the CPU is held by `/BUSRQ` all the time, except while a monostable it has enabled is running.

So:

| VSEL | ESEL | DSEL | CPU | The picture |
| --- | --- | --- | --- | --- |
| 0 | 0 | 0 | runs; no access to the video RAM (writes are lost, reads see no video RAM *(check)*) | normal |
| 1 | 0 | 0 | runs, **with access at any time, including during the display** | black wherever the display is reached while VSEL is set |
| 1 | 1 | 0 | runs only in each line's blanking (about 15µs after DE falls), with access | normal |
| 1 | 0 | 1 | runs only in the frame's blanking (about 2.2ms after CURSOR), with access | normal |
| 1 | 1 | 1 | runs in either | normal |
| 0 | 1 or 0 | 1 or 0 | is held as above, without access | normal |

The answer is yes: the video RAM can be reached outside the vertical blank. With ESEL, the CPU is held to the line blanking, about 15µs in every 64µs line. With VSEL alone, the CPU can reach it at any time, at the cost of black in the picture. BASIC sets these bits only around its screen work : ESEL first ($40), then $E8 or $E4, so it writes in the line and the frame blanking **R**. Clearing DSEL or ESEL resets its monostable, so the window ends.

For the emulator: the CPU reads and writes banks 2 and 3 only while VSEL is set. With DSEL or ESEL set, the CPU stops until the next window opens, then runs for the window's length. When VSEL is set outside such a window, the display shows black for the characters scanned meanwhile. The monostable periods depend on the parts' tolerances (a 4538's period is about R x C), so they are approximate.

### 4.2 Writing outside the blanking **S**

Writing to the video RAM while the picture is being drawn works: the data reaches the RAM. What it costs is the picture. This is what happens while VSEL is set and the CPU is running (no ESEL or DSEL window holding it), from the parts in section 4.1:

- **The CPU's cycles reach the video RAM.** Its `/RAS`, `/TCAS` and write strobe (BUNGLE) pass through IC51 to `/VRAS`, `/VCASI`, `/VCASII` and GEORGE. Writes are stored and reads return the RAM's contents.
- **The video stops fetching.** The video timing's `/VRAS` (IC7) is gated off by VCLR, and VRESET holds the fetch flip-flops (IC19, IC22) reset.
- **The pixel latches are cleared.** VCLR holds the latches that feed the shift registers (IC56, IC78, IC80, 74LS273s) at 0. All three planes give 0 for every character cell scanned meanwhile, so those cells are **black**, whatever the `PAPER` colour. The border and blanking are not affected, as nothing is displayed there anyway.
- **It goes by whole character cells.** VCLR is a flip-flop (IC76) clocked by the character clock (IC9 pin 5), so the CPU takes and gives back the RAM at character boundaries. The display picks up again at the next character after VSEL is cleared.
- **What shows depends on how long VSEL stays set during the display.** A short write leaves a black dash a few characters long on the line being scanned. A longer one blanks a band, and holding it for a whole frame blanks the picture. Since the dashes appear wherever the beam happens to be, they look like flicker or "snow" that moves from frame to frame.
- **Refresh.** The video RAMs (4116s) are refreshed by the video's fetches. While the CPU has them, its own cycles, which include the Z80's refresh cycles, pass through IC51 instead, so they should stay refreshed *(check: trace `/RAS` in refresh cycles through IC51)*.

ESEL or DSEL avoids all of this. The CPU is held on `/BUSRQ` until a blanking window opens, so it only ever has the RAM while nothing is being displayed. The cost is speed: with ESEL the CPU runs for about 15µs of each 64µs line, a quarter of the time, and with DSEL for about 2.2ms of each 20ms frame, about 11%. Probably this is why the 48K manual says `PROTECT` (fewer planes written) makes drawing faster *(check in the ROM which bits BASIC sets around its screen writes)*.

With VSEL clear, the CPU's strobes do not reach the video RAM. Writes to banks 2 and 3 are presumably lost and reads see nothing useful *(check)*.

For the emulator: while VSEL is set and the CPU is not held, CPU reads and writes go to banks 2 and 3, and every character cell the display scans meanwhile is drawn black. Programs that write with VSEL alone (for speed) should show the dashes, as on the real machine.

## 5. Tape

- **Out** : the DAC (port $84), with port $80 bit 1 set.
- **In** : keyboard row 0 bit 0, with port $80 bit 1 set **E**.
- `TAPE n` sets the speed (0-5); 3 is 1500 baud and 5 is 2100 baud **M**.
- The emulator loads `.tap` files directly, and does not make the tape signal (`documents/plan.md`, decision 10).

## 6. Expansion

- The 40-way INTERFACE plug at the rear: the disk pack and the joystick pack fit there **M**. Its pin list is in the 48K manual's Appendix 4: D0-D7, the Z80's control lines, 8MHz, `/REFRESH`, `/RAS`, `/CAS`, XROM, `/XROM II`, `/XPRES`, WREN4, RDEN4, and the address lines in pairs on 8 pins (A0/A7, A1/A8 ... A13/A15), multiplexed as the RAM addresses are **M** *(check against PL2 on the schematic)*.
- Bank 3 (the green planes) is not on the main board: its RAS and CAS (`/VRAS`, `/BANK3CAS`) go to the VIDEORAM plug, PL4 **S**.
- The serial port (RS232) and the parallel printer are driven by the 96K's extension ROM (`EXT PPRINT` / `EXT SPRINT`) **M**. They are not emulated.
- The light pen uses the 6845's light pen registers (`LIGHT PEN(0)`, `LIGHT PEN(1)`) **M**. It is not emulated.

## 7. Still to settle

- What the CPU sees reading banks 2 and 3 without VSEL (section 4.1) : the emulator reads $FF.
- What the NMI from port $84 bit 7 is for (section 3.4).
- The bank latch's state at power-up (section 2.3) : the emulator starts it at 0.
- The joystick polarity : the emulator reads 0 for pressed.
- The picture blanked by VSEL, on a real Lynx : `tapes/tests/vselflash.tap` shows it.
- `source/scripts/compliance.py` checks the emulator against this document.
