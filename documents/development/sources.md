# Sources

No code was copied from another emulator. MAME (`camplynx.cpp`), Jynx and zx84 were read for information only.

## The framework

| Source | Used for |
| --- | --- |
| commander-x16, `2750120` (the owner's) | common, display, usb, hid, keyboard, sound, storage, roms, network, the build and the runtime |
| aquarius-plus, `9bd64d0` (the owner's) | The Z80 and its debugger ; the menu, settings and much of `control` and `control.py`, by way of the Enterprise |

## The licence, and what may be published

- **MIT** (`LICENSE`), with the parts by others in `NOTICE`.
- **The manuals, schematics, ROMs and tapes aren't ours to publish**, so they aren't in the repository. The owner's copy has them in `documents/reference` and `disks/tapes`. What was learned from them is in `hardware.md`.

## documents/reference/manuals

Typeset from scans in <https://github.com/ukscone/Camputers-Lynx/tree/master/Manuals> (16th December 2026) with `source/scripts/typeset.py` : proofread, the tables and listings redrawn, the cover and back pages left out where they are only a logo. Each says on its title page what was changed.

| File | From | What | For |
| --- | --- | --- | --- |
| `96k.pdf` | `Camputers Lynx 96k User Manual.pdf` | 96K User Manual, 10 pages : the extension EPROM (printer, light pen, joystick, the data store, the EXT commands), the memory map, the changes in version 2.0 of BASIC | The 96K's ROM, and its banks |
| `dos.pdf` | `lynxdos-manual-scans.zip` (photographs) | Lynx DOS Manual, provisional issue 1983, 26 pages : reconstructed ; the commands, the disk and file formats, the error codes | Disks |
| `joystick.pdf` | `Lynx Joystick Interface.pdf` | Lynx Joystick Interface, 3 pages : ports $7A and $7B | Joysticks |
| `forth.pdf` | `Camputers Lynx Forth.pdf` | Lynx FORTH (Camsoft 1983), 33 pages : the Lynx extensions and the fig-FORTH glossary | Software |
| `48k.pdf` | `48kUserManual.zip` | The Camputers Lynx User Manual (48K), 110 pages : BASIC (the earlier version, ROM set 2), the keyboard, tape, graphics, the monitor ; the appendices (errors, shorthand, ASCII, the connectors' pins, the summary) | BASIC, the keyboard, tape ; the connectors |

Left out : the 128K's manuals, and the CP/M manual (128K, and not wanted) ; the cassette operation leaflet, the DOS disk programming notes and the printer technical manual (not wanted for now) ; the software manuals other than Forth.

## documents/reference/schematic96k

From <https://github.com/Board-Folk/Camputers-Lynx/tree/main/Lynx%2096> (16th December 2026) : a KiCad redrawing of the **Lynx 48/96K, Issue 4** board. KiCad 7 schematic files (text, can be searched) : `lynx96.kicad_sch` (the top sheet), `_cpurom`, `_bank` (bank switching), `_ram`, `_ramsignals`, `_crtc`, `_videotiming`, `_systemtiming`, `_io`, `_pal`, `_expansion`, `_power`, and the symbol library `LYNX.kicad_sym`. `jumper-settings.pdf` : the board's jumpers (48K or 96K). The board layout (`lynx96.kicad_pcb`, 58MB), Gerbers and BOM are not copied. The repository has no licence file.

This is the schematic for the 48K and 96K, so it replaces the 128K's (`~/Downloads/Lynx 128 (AKL v1.0).pdf`) for the memory, banks and ports.

## The ROMs' disassembly (online, not copied)

<https://github.com/w5Mike/Lynx-Rom-Analysis> (Mike Panter ; read 16th December 2026, commit `86f5c45`) : a disassembly of the 48K's L014 ROM (`Lynx_48k_Rom.ASM`, set 1 here, which it reassembles to exactly) and the 96K's (`Lynx_96k_Rom.ASM`), with labels and comments from Camputers' own 1984 source of the "Davis" ROM (set 2), the system variables (`Lynx.def`), BASIC's tokens and the font. Some of its comments were written by an AI and may be wrong, it says. "Free to distribute, with attribution" ; read for information, as MAME is (plan decision 4).

It agrees with what was found from the ROMs (`hardware.md`) : the NMI vector at $6294 (`SYSVAR_NMIRAM`, to $3B32, not implemented), and the tape's variables $629C-$629F (`CASLEV` the input threshold, `COARSE` and `FINE` the speed, `SYNCLEN` the leader) set by `TAPE` from the table at $0DAD. It adds $62A0 (`PLYLEV`) : the DAC level LOAD sets as the tape input comparator's reference.
