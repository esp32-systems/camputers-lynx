# camputers-lynx

### Camputers Lynx emulation on the ESP32-P4-PC board

This is an emulator for the Camputers Lynx, a British home computer of 1983, as the 48K and the 96K. It runs on the Olimex ESP32-P4-PC (HDMI, USB keyboard and gamepads, SD card) and, with the same code, on a PC. Its ROMs aren't here : `documents/roms.md` says which they are, and where they go. `documents/limits.md` says how close it is to a real Lynx.

| | |
| :-: | --- |
| **Tapes** | `.tap` files load at once. What is saved goes into a new one. |
| **Disks** | The 96K's, with Lynx DOS : `.ldf` files of 200K and 800K, read, written and formatted. |
| **The picture** | Eight colours, with the Lynx's blanking while a program has the video RAM. |
| **The menu (Print Screen)** | Tapes, which Lynx, joysticks and the speed. |
| **The debugger (Scroll Lock)** | The registers, code disassembled, the latches and memory. Step, step over, run to a breakpoint, reset. |

```
make -C source/lynx run         on the PC
make -C source/lynx upload      on the board
```

## Documents

| In `documents/` | |
| --- | --- |
| `install.md` | Putting a ready made version on the board, or on Windows |
| `roms.md` | The ROMs it needs, and where they go |
| `usage.md` | How to build it and use it, the options, tapes, the keys, and `control.py` |
| `limits.md` | What isn't emulated, or isn't exactly |
| `enhancements.md` | What it has that a real one doesn't |
| `validation.md` | Programs that were tried |
| `todo.md` | What is left to do |
| `components/` | A page for each part |
| `development/` | For working on it. Start with `aistatus.md` |

It is under the MIT licence (`LICENSE`), with some parts by others (`NOTICE`).
