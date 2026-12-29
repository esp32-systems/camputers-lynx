# Limits

What isn't emulated, or isn't exactly.

## Not done

- **The 128K Lynx.** It is a different machine.
- **The serial and parallel printers, and the light pen.** Port $84 reads as $FF, so a program that prints doesn't wait.
- **The speaker switch** (port $80, bit 0).

## Tapes

- **They load at once.** The ROM's tape routines are done by the emulator, so there is no sound, and a program that times the tape itself won't work. Those that read bits through the ROM do (the Level 9 adventures).
- **A real cassette can't be used**, but a recording can be converted (`usage.md`).

## Disks

- **Only on the 96K.** The CP/M disks start, but they are for the 128K Lynx, so they don't run.
- **A drive is the kind its disk is** : one side and 40 tracks for a 200K file, two and 80 for 800K. Real 800K drives could read 200K disks with a program.
- **The disk system is only there while a disk is in**, or was at the last restart. Its ROM covers memory that some of the 96K's tapes use, such as Jet Set Willy. If one stops with "NOT YET IMPLEMENTED", take the disks out and restart.
- **Copy protection isn't kept**, as an `.ldf` file is only the sectors.

## The machine

- **Starting up is flat out**, until BASIC is ready, so its beep isn't heard.
- **Blanking is grey**, unless the menu says black, as it is on a Lynx.
- **The timing was checked against the hardware's documents**, and not with a real Lynx.
- **When it is late**, it doesn't draw every frame.
- **The 48K's disk ports** aren't there, as on a Lynx without the disk interface.
