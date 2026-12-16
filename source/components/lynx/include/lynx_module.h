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

//
//      What is chosen : in lynx.cfg, the command line and the menu (lynx_config.c).
//
typedef struct {
    int     model;                                                                  // LYNX_48K, LYNX_96K
    int     romSet;                                                                 // The 48K's : 1 or 2
    bool    joystick;                                                               // The Joystick Interface is fitted
    bool    padKeys;                                                                // Gamepad 1 presses the cursor keys and space
    bool    fast;                                                                   // Flat out
    bool    showBlanking;                                                           // VSEL's blanking grey, not black
    char    tape[FS_MAXFILENAMESIZE+1];                                             // The tape in, or ""
} LYNXCONFIG;

extern LYNXCONFIG lynxConfig;
void LYNXConfigLoad(void);                                                          // lynx.cfg, from the storage
void LYNXConfigSave(void);

void LYNXSetROM(int model,int romSet,const uint8_t *rom,int size);                  // Give it the ROMs, before :
void LYNXInitialise(void);
void LYNXStart(void);                                                               // The model chosen, from power up
void LYNXReset(void);
void LYNXRunFrame(void);                                                            // A frame, and the keyboard.
int LYNXFrameMicroseconds(void);                                                    // How long the last one was (the 6845 sets it)
uint8_t LYNXPeek(uint16_t address);                                                 // As the CPU would read it now
void LYNXPoke(uint16_t address,uint8_t data);
void LYNXOutPort(uint16_t port,uint8_t data);
uint8_t LYNXInPort(uint16_t port);
bool LYNXIsRunningFast(void);                                                       // Flat out : chosen, or starting up
uint8_t LYNXReadPhysical(uint32_t address);                                         // $0xxxx user RAM, $1xxxx bank 2 (blue, red)
void LYNXWritePhysical(uint32_t address,uint8_t data);                              // $2xxxx bank 3 (greens), $3xxxx ROM (read only)
void LYNXRedraw(void);                                                              // Draw all the picture again
void LYNXDebugInfo(int line,char *buffer);                                          // The debugger's machine lines

void LYNXTypeText(const char *text);                                                // Type, as on the keyboard
bool LYNXIsTyping(void);
bool LYNXIsReady(void);                                                             // BASIC is waiting for a line
bool LYNXGetTextScreen(uint8_t *chars,int *columns,int *rows);                      // Read from the picture
#define LYNX_SCREEN_COLUMNS (42)
#define LYNX_SCREEN_ROWS    (25)

bool LYNXTapeInsert(const char *name);                                              // A .tap (and the rest of its numbered set)
void LYNXTapeEject(void);
bool LYNXTapeNeeds96K(void);
bool LYNXTapeCommand(char *buffer,int size,bool run);                               // What to type to load its first program

void LYNXTapeAutoLoad(bool run);                                                    // Type that, when BASIC is ready

void LYNXSoundInitialise(void);
bool LYNXMenuUpdate(void);                                                          // F12, F7 : true if open, the Lynx stops
