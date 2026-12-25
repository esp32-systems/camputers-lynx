# Lynx

`source/components/lynx`

The machine : memory and its banks, the 6845, the picture, sound, keyboard, joysticks, tapes, and running at the right speed.

## Usage

```c
LYNXSetROM(LYNX_96K_ONLY,rom,size); // For each LYNXMACHINE, before :
LYNXInitialise();
LYNXSetMachine(LYNX_96K_ONLY);      // Change the machine, and start it
LYNXTapeStart(name,true);           // Put a tape in, start the Lynx it needs, load and run it
bool ran = LYNXUpdate();            // Call it all the time : it runs a frame when one is due
if (LYNXIsReady()) LYNXTypeText("PRINT 6*7\n");
```

`lynxConfig` has what is chosen : the model, the joystick interface, the blanking's colour, the tape.

## Details

- **A line at a time**, but within it the Z80 is stopped wherever the video RAM changes hands, the cursor's interrupt comes, or the sound changes. The picture's blanked cells are worked out from that.
- **The 6845 sets a frame's length**, so programs can change it.
- **Traps** : the ROM that is run has `ED ED n` over the first bytes of some routines, for keys, BASIC's prompt and the tape. What a program reads of the ROM isn't changed.

## Files

| File in `src/` | |
| --- | --- |
| `lynx_machine.c` | Memory, ports, the Z80, a line and a frame |
| `lynx_run.c` | Frames at the right speed, pausing |
| `lynx_crtc.c` | The 6845 |
| `lynx_video.c` | The three planes to the display. Only lines that have changed are drawn |
| `lynx_sound.c` | The DAC, and recording |
| `lynx_keyboard.c`, `lynx_joystick.c` | Keys, gamepads and the keypad |
| `lynx_traps.c` | The ROM's traps, typing, and whether BASIC is ready |
| `lynx_tape.c` | Tape images |
| `lynx_screen.c` | The text on the screen, by matching the font |
