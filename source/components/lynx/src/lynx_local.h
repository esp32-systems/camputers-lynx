// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_local.h
//      Purpose :   The Lynx : shared between its parts.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdio.h>
#include <string.h>
#include "lynx.h"

#define LYNX_CLOCK      (4000000)                                                   // The Z80's T-states a second

#define P80_CASSETTE    (0x02)                                                      // Port $80, the video latch
#define P80_BANK2OFF    (0x04)                                                      // (BANK2SEL : 0 selects bank 2)
#define P80_BANK3OFF    (0x08)                                                      // (BANK3SEL : 0 selects bank 3)
#define P80_KSEL        (0x10)                                                      // Show the alternate green
#define P80_VSEL        (0x20)                                                      // The CPU has the video RAM
#define P80_ESEL        (0x40)                                                      // Hold the CPU but in line blanking
#define P80_DSEL        (0x80)                                                      // Hold the CPU but in frame blanking

extern uint8_t lynxBank1[0x10000];                                                  // User RAM (16K used on the 48K)
extern uint8_t lynxBank2[0x4000];                                                   // Blue ($0000), red ($2000)
extern uint8_t lynxBank3[0x4000];                                                   // Alternate green ($0000), green ($2000)
extern uint8_t lynxPort80;

uint8_t LYNXRomByte(uint16_t address);                                              // The ROM itself, not patched
uint8_t LYNXReadRAM(uint16_t address);                                              // User RAM, whatever the banks
void LYNXWriteRAM(uint16_t address,uint8_t data);

//
//      The 6845 (lynx_crtc.c).
//
typedef struct {
    bool    displayed;                                                              // A line of the picture
    int     line;                                                                   // Which, from the top
    uint16_t address;                                                               // Its first byte in each 8K plane
    int     cursorColumn;                                                           // CURSOR in this line : its column, or -1
    bool    frameEnd;                                                               // The last line of the frame
} CRTCLINE;

void CRTCReset(void);
void CRTCWrite(int rs,uint8_t data);
uint8_t CRTCRead(int rs);
void CRTCNextLine(CRTCLINE *line);                                                  // The line about to be scanned
int CRTCLineThirds(void);                                                           // Its length, in thirds of a T-state
int CRTCColumns(void);                                                              // Characters displayed (R1)
int CRTCDisplayedLines(void);

//
//      The picture (lynx_video.c).
//
void VIDStartFrame(bool draw);
void VIDDrawLine(const CRTCLINE *line,const uint8_t *blanked);                      // blanked[column] : the CPU had the RAM

//
//      Traps : places in the ROM where the emulator does the work (lynx_traps.c). The ROM the
//      CPU runs has ED ED n there ; what it reads as data is the ROM as it was.
//
enum { TRAP_KEY,TRAP_LINE,TRAP_ENTERED,                                             // Keys
       TRAP_SYNC,TRAP_BYTEIN,TRAP_BITIN,TRAP_LEADER,TRAP_BYTEOUT,TRAP_STOP,                    // Tape
       TRAP_LOAD };                                                                 // (Four places CALL $0C26)

void LYNXPatchROM(uint8_t *code);                                                   // Put the traps in
void LYNXTrap(int n);
void LYNXTrapsReset(void);
void LYNXTrapsFrame(void);                                                          // Each frame
bool LYNXTypedKey(int *row,int *bit,bool *shift);                                   // Typing, for the matrix

//
//      Tapes (lynx_tape.c).
//
void TAPEFind(const char *name);                                                    // LOAD "name" : find its image
bool TAPESync(bool wantName);                                                       // To the next block : false if there is none
uint8_t TAPERead(void);
int TAPEReadBit(void);                                                               // -1 : the tape has ended
void TAPEWriteLeader(void);
void TAPEWrite(uint8_t data);
void TAPEStop(void);                                                                // Motor off : what was saved goes out

//
//      Disks (lynx_disk.c).
//
const uint8_t *DSKGetROM(void);                                                     // NULL if it isn't there now
void LYNXDiskConnected(void);                                                       // The first disk is in : the ROM is there
void DSKReset(void);
void DSKUpdate(void);                                                               // Each frame
uint8_t DSKRead(uint8_t port);                                                      // $50-$57
void DSKWrite(uint8_t port,uint8_t data);                                           // $54-$58

//
//      The keyboard and joysticks (lynx_keyboard.c, lynx_joystick.c), sound (lynx_sound.c).
//
void LYNXKeyboardUpdate(void);
uint8_t LYNXKeyboardRow(int row);
void LYNXJoystickUpdate(void);
uint8_t LYNXJoystickRead(int which);
void LYNXJoystickKeys(uint8_t *matrix);                                             // Gamepad 1 as the cursor keys and space
void LYNXSoundRun(int tStates,uint8_t level);                                       // The DAC was at level for that long
