// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_module.h
//      Purpose :   The Camputers Lynx 48K and 96K : memory, I/O, the 6845 and the Z80, interface.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Written from documents/hardware.md (the schematic and the manuals). MAME and Jynx were
//      read for information only : no code is taken from them.
//

#pragma once

#include "common_module.h"
#include "storage_module.h"

#define LYNX_48K        (0)                                                         // The models
#define LYNX_96K        (1)
#define LYNX_ROM_SIZE   (0x6000)                                                    // $0000-$5FFF at most

typedef enum { LYNX_48K_SET1,LYNX_48K_SET2,LYNX_96K_ONLY,LYNX_MACHINES } LYNXMACHINE; // A model, with one of its ROM sets

//
//      What is chosen. A change of model or ROM set needs LYNXSetMachine().
//
typedef struct {
    int     model;                                                                  // LYNX_48K, LYNX_96K
    int     romSet;                                                                 // The 48K's : 1 or 2
    bool    joystick;                                                               // The Joystick Interface is fitted
    int     firstStick;                                                             // The first gamepad's (and the keypad's) : 0 left, 1 right, 2 both
    bool    padKeys;                                                                // Gamepad 1 presses the cursor keys and space
    bool    showBlanking;                                                           // VSEL's blanking grey, not black
    char    tape[FS_MAXFILENAMESIZE+1];                                             // The tape in, or ""
} LYNXCONFIG;

extern LYNXCONFIG lynxConfig;

void LYNXSetROM(LYNXMACHINE machine,const uint8_t *rom,int size);                   // Give it the ROMs, before :
void LYNXInitialise(void);
void LYNXStart(void);                                                               // The model chosen, from power up
void LYNXReset(void);
void LYNXSetMachine(LYNXMACHINE machine);                                           // Change to it, from power up
LYNXMACHINE LYNXGetMachine(void);
const char *LYNXMachineName(LYNXMACHINE machine);
void LYNXRunFrame(bool draw);                                                       // A frame, and the keyboard.
uint32_t LYNXGetFrameCount(void);                                                   // Since it was started
int LYNXFrameMicroseconds(void);                                                    // How long the last one was (the 6845 sets it)
uint8_t LYNXPeek(uint16_t address);                                                 // As the CPU would read it now
void LYNXPoke(uint16_t address,uint8_t data);
void LYNXOutPort(uint16_t port,uint8_t data);
uint8_t LYNXInPort(uint16_t port);
bool LYNXIsRunningFast(void);                                                       // Flat out : chosen, or starting up
uint8_t LYNXGetBankLatch(void);                                                     // Port $7F, and $80
uint8_t LYNXGetVideoLatch(void);
uint8_t LYNXReadPhysical(uint32_t address);                                         // $0xxxx user RAM, $1xxxx bank 2 (blue, red)
void LYNXWritePhysical(uint32_t address,uint8_t data);                              // $2xxxx bank 3 (greens), $3xxxx ROM (read only)
void LYNXRedraw(void);                                                              // Draw all the picture again
void LYNXDebugInfo(int line,char *buffer);                                          // The debugger's machine lines

void LYNXTypeText(const char *text);                                                // Type, as on the keyboard
bool LYNXIsTyping(void);
int LYNXTypingLeft(void);                                                           // Characters
void LYNXKeyboardWait(void);                                                        // Ignore the keys down now, until they go up
void LYNXHoldJoystick(int player,uint8_t buttons,int frames);                       // Up 1, down 2, left 4, right 8, fire 10
bool LYNXIsReady(void);                                                             // BASIC is waiting for a line
bool LYNXGetTextScreen(uint8_t *chars,int *columns,int *rows);                      // Read from the picture
#define LYNX_SCREEN_COLUMNS (42)
#define LYNX_SCREEN_ROWS    (25)

bool LYNXTapeInsert(const char *name);                                              // A .tap (and the rest of its numbered set)
void LYNXTapeEject(void);
bool LYNXTapeStart(const char *name,bool run);                                      // Put it in, start the Lynx it needs, and load it
bool LYNXTapeNeeds96K(void);
bool LYNXTapeCommand(char *buffer,int size,bool run);                               // What to type to load its first program

void LYNXTapeAutoLoad(bool run);                                                    // Type that, when BASIC is ready

//
//      The 96K's disks (lynx_disk.c) : 200K or 800K .ldf files. They need the DOS ROM, at $E000 until it is told to go.
//
#define LYNX_DRIVES     (2)
#define LYNX_DOS_SIZE   (0x2000)
void LYNXSetDOS(const uint8_t *rom);                                                // NULL : there isn't one
bool LYNXHasDOS(void);
bool LYNXDiskInsert(int drive,const char *name);                                    // NULL takes it out ; false if it can't be used
bool LYNXDiskCreate(const char *name);                                              // An empty one, for EXT FORMAT
const char *LYNXDiskName(int drive);                                                // "" for none
bool LYNXDiskIsBusy(void);
void LYNXDiskSave(void);                                                            // What has been written, now

void LYNXSoundInitialise(void);
void LYNXSoundClear(void);                                                          // Drop what hasn't been played
bool LYNXRecordSound(const char *name);                                             // To a .wav (the PC)
void LYNXRecordSoundEnd(void);

extern uint64_t lynxTimeCPU,lynxTimeVideo,lynxTimeOther;                            // Microseconds spent, ever
extern uint64_t lynxTStates;                                                        // Run, ever

//
//      Running it at the right speed (lynx_run.c)
//
#define LYNX_MAX_SPEED  (16)                                                        // Times real speed ; 0 is flat out
bool LYNXUpdate(void);                                                              // Run a frame if it is time : true if it did
void LYNXSetSpeed(int times);                                                       // 1-16 ; 0 flat out
int LYNXGetSpeed(void);
void LYNXPause(bool on);
bool LYNXIsPaused(void);
void LYNXRunFrames(uint32_t frames);                                                // Run them, then pause
uint32_t LYNXFramesLeft(void);
uint32_t LYNXGetFramesDrawn(void);                                                  // Ever
void LYNXDrawNextFrame(void);                                                       // Whatever the speed (a screenshot)
void LYNXStartClock(void);                                                          // Time starts again from now
const char *LYNXBuildCommit(void);
