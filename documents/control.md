# control.py

`source/scripts/control.py` controls the emulator from a PC, while it runs. It is the same for all of these emulators. What is only for this one is in `machine.py`, beside it.

- **The board** is controlled through its USB-C port, the one that it is programmed by. It needs pyserial (`pip install pyserial`). `--port` is for a port that isn't /dev/ttyACM0. The board's log is off while it talks.
- **The PC version** has to have been started with `-control`. Then use `-r`, or `--port tcp:localhost:<port>` for another port.

```
python3 source/scripts/control.py <command> ...         the board
python3 source/scripts/control.py -r <command> ...      the PC version
```

`-h` lists the commands. `-t <seconds>` is how long `run` waits, and `-v` shows what is sent.

Numbers are in hex (`$` or `0x` may go before them, `#` for decimal), but counts of frames and seconds are in decimal.

## Files

| Command | What it does |
| --- | --- |
| `ls [dir]` | list the storage (SD card) |
| `get <file> [local]` | copy a file from the storage |
| `put <local> ... [file\|dir/]` | copy a file to the storage, or several into a directory |
| `rm <file> ...` | delete files, or empty directories |
| `mv <old> <new>` | rename a file |
| `mkdir <dir>` | make a directory |
| `roms [local dir]` | put the ROMs in /systems/roms/camputers-lynx (from build/roms/camputers-lynx) |

## Disks, tapes and cartridges

| Command | What it does |
| --- | --- |
| `tape [name \| -]` | what tape is in, or change it |
| `start <file>` | put in a tape that is on the storage, and load it |
| `disk [drive] [name \| -]` | what is in the drives (0 1), or change it |
| `eject [drive]` | take a disk out |
| `try <local>` | copy a file from the PC to the storage, and start it |

## The machine

| Command | What it does |
| --- | --- |
| `reset [cold]` | reset the Lynx ; cold clears the memory |
| `pause` | stop it |
| `resume` | and let it go on |
| `run <frames>` | run that many frames (in decimal), then pause |
| `status` | paused or not, and the frame count |
| `speed [n]` | show or set the speed : 1-16 times, 0 flat out |
| `bench [seconds]` | run flat out for a time (default 10) : its speed |
| `cores [seconds] [speed]` | what each core is doing (default : 10 seconds, real speed) |
| `machine [48k\|48k2\|96k]` | show the machine, or change it (48k2 has ROM set 2) |
| `ready` | wait until all is typed, and BASIC is at its prompt |
| `sound` | what was played in the last 10ms |

## Memory and registers

| Command | What it does |
| --- | --- |
| `peek [real] <address> [count]` | show memory, as the CPU sees it ; real : whatever is paged : 0xxxx the 64K, 1xxxx blue and red, 2xxxx the greens, 3xxxx the ROM |
| `poke [real] <address> <byte> ...` | change memory |
| `port <port> [value]` | read a port, or write to it |
| `pages` | the bank latch (port 7F) and the video latch (80) |
| `regs [reg=value ...]` | show the registers, or change them (AF BC DE HL IX IY SP PC AF' BC' DE' HL' I R IM IFF) |
| `load <local> [address] [go]` | put a program from the PC in memory, and start it there |

## Keys and joysticks

| Command | What it does |
| --- | --- |
| `key <keys> ...` | press keys, one after another. Those joined with + go together (ctrl+shift+a) ; scroll is the debugger's |
| `type <text>` | type it ; \n is RETURN |
| `joy [player] <moves> ...` | move a joystick : up down left right fire, one after another. Those joined with + go together (left+fire), and left:20 holds it for 20 frames, left:0 until the next |

## The picture

| Command | What it does |
| --- | --- |
| `shot [local]` | save the display, as a PNG file (default shot.png), or a .ppm |
| `menu` | the emulator's menu, as text |
| `screen` | the text on the screen |

Old words that still work : `in` (tape), `memory` (peek real), `play` (try), `program` (start), `text` (screen).

A script can use it too : `import control`, `link = control.Link("tcp:localhost:6565")`, then `control.Run(link,[ "type","hello\n" ])`.
