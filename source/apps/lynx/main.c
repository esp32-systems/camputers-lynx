// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Camputers Lynx 48K and 96K.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "lynxpc.h"
#include <string.h>
#include <stdlib.h>
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

extern const uint8_t lynxRom48Set1[],lynxRom48Set2[],lynxRom96[];                   // rom*.c, made from roms/
extern const uint32_t lynxRom48Set1_size,lynxRom48Set2_size,lynxRom96_size;

static const char *romFile = NULL,*loadFile = NULL,*typeText = NULL;
static bool runProgram = false;

static void _ROMs(void) {
    LYNXSetROM(LYNX_48K,1,lynxRom48Set1,lynxRom48Set1_size);
    LYNXSetROM(LYNX_48K,2,lynxRom48Set2,lynxRom48Set2_size);
    LYNXSetROM(LYNX_96K,1,lynxRom96,lynxRom96_size);
}

/**
 * @brief      Read the command line (the runtime's ; the board has none), over lynx.cfg.
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-48k") == 0) lynxConfig.model = LYNX_48K;
        if (strcmp(option,"-96k") == 0) lynxConfig.model = LYNX_96K;
        if (strcmp(option,"-set1") == 0) lynxConfig.romSet = 1;
        if (strcmp(option,"-set2") == 0) lynxConfig.romSet = 2;
        if (strcmp(option,"-black") == 0) lynxConfig.showBlanking = false;
        if (strcmp(option,"-fast") == 0) lynxConfig.fast = true;
        if (strcmp(option,"-padkeys") == 0) lynxConfig.padKeys = true;
        if (strcmp(option,"-run") == 0) runProgram = true;
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (value == NULL) continue;
        if (strcmp(option,"-rom") == 0) romFile = value;
        if (strcmp(option,"-load") == 0) loadFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
    }
}

/**
 * @brief      -rom : another ROM, for the model chosen.
 */
static void _OtherROM(void) {
    static uint8_t rom[LYNX_ROM_SIZE];
    FILE *f = fopen(romFile,"rb");
    int n = (f != NULL) ? fread(rom,1,LYNX_ROM_SIZE,f) : 0;
    if (f != NULL) fclose(f);
    if (n < 0x2000) { LOG("%s is not a Lynx ROM",romFile);return; }
    LYNXSetROM(lynxConfig.model,lynxConfig.romSet,rom,n);
}

/**
 * @brief      -type : the text, with \n for RETURN.
 */
static void _Type(const char *text) {
    char buffer[256];
    int n = 0;
    for (;*text != '\0' && n < 255;text++) {
        if (text[0] == '\\' && text[1] == 'n') { buffer[n++] = '\n';text++; }
        else buffer[n++] = *text;
    }
    buffer[n] = '\0';
    LYNXTypeText(buffer);
}

/**
 * @brief      Run the Lynx, at its speed.
 *
 * @return     Never returns on the board.
 */
int MAINPROGRAM(void) {
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    STGInitialise();
    LYNXConfigLoad();
    _Options();
    _ROMs();
    if (romFile != NULL) _OtherROM();
    if (loadFile != NULL) { if (LYNXTapeInsert(loadFile) && LYNXTapeNeeds96K()) lynxConfig.model = LYNX_96K; }
    else if (lynxConfig.tape[0] != '\0') LYNXTapeInsert(lynxConfig.tape);
    LYNXInitialise();
    if (loadFile != NULL) LYNXTapeAutoLoad(runProgram);
    LOG("Camputers Lynx %s, ROM set %d",lynxConfig.model == LYNX_96K ? "96K" : "48K",lynxConfig.romSet);
    #ifdef CPU_DEBUGGER
    DBGSetMachine(LYNXPeek,LYNXDebugInfo,LYNXReset);
    #endif
    uint64_t next = COMClockMicroseconds(),busy = 0,since = next;
    int frames = 0;
    while (COMAppRunning()) {
        CTLUpdate();                                                                // Commands from the PC
        bool menu = LYNXMenuUpdate();                                               // The menu (F12)
        uint64_t now = COMClockMicroseconds();
        if (LYNXIsRunningFast()) next = now;                                        // Flat out : no waiting.
        if (now >= next && !CTLIsPaused() && !menu) {
            LYNXRunFrame();
            next += LYNXFrameMicroseconds();                                        // (The 6845 sets how long.)
            if (now > next + 100000) next = now;                                    // Too far behind : don't catch up.
            if (typeText != NULL && loadFile == NULL && LYNXIsReady()) { _Type(typeText);typeText = NULL; }
            busy += COMClockMicroseconds() - now;
            if (++frames == 500) {                                                  // Every 10 seconds, how busy.
                now = COMClockMicroseconds();
                LOG("%u%% busy, %uus a frame, %uK of on chip memory free",(unsigned)(busy * 100 / (now - since)),
                                (unsigned)(busy / frames),(unsigned)(COMGetFreeSystemMemory() / 1024));
                frames = 0;busy = 0;since = now;
            }
        }
        COMUpdate();
    }
    return 0;
}
