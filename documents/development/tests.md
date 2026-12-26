# Tests

| Test | |
| --- | --- |
| `source/tests/compliance/compliance.py` | 70 checks against `hardware.md` : the banks, ports, keyboard, joysticks, timing, interrupts, BREAK, the picture, and BASIC on both models. 25 seconds |
| `source/tests/disk/disk.py <ROMs>` | Lynx DOS formats, saves to and loads from its own disks, of both sizes, on the PC. 7 checks |
| `source/tests/video/vsel.tap` | Fills the screen in a new colour each pass, and SPACE changes how. `vselbasic.tap` is the same from BASIC, and `vselflash.tap` only switches VSEL. Their sources are beside them |

```
build/lynx -headless -storage disks -control &
python3 source/tests/compliance/compliance.py -r
```

`-r` is the PC's. Without it, it tries the board. It starts the Lynx again, and leaves it as a 48K.

To see that a change has altered nothing, run every tape before and after, and compare the files :

```
build/lynx -headless -storage disks -load <tape> -run -speed 0 -frames 2500 -screenshot 1.ppm -dump 1.mem -wav 1.wav
```

It is the same every time. Eight can be run at once, and all of them take 15 seconds.
