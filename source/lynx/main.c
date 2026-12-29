// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Camputers Lynx emulator
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Runs the Lynx in real time, a frame (a 50th of a second) at a time. Scroll Lock stops it, in the
//      debugger (the runtime's -debug starts it stopped), and Print Screen opens the menu. In the runtime
//      the options in help.txt can be given.
//

#include "lynx.h"
#include "input.h"
#include "menu.h"
#include "roms_module.h"
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#include "storage_module.h"
#endif

static ROMFILE romFiles[LYNX_MACHINES + 1] = {                                      // In /systems/roms/camputers-lynx, in LYNXMACHINE's order
    { "lynx48k-set1.rom",0x4000,NULL },
    { "lynx48k-set2.rom",0x4000,NULL },
    { "lynx96k.rom",0x5000,NULL },
    { NULL,0,NULL }
};

static const char *tapeOption = NULL,*typeOption = NULL,*screenshot = NULL,*dumpFile = NULL;
static const char *diskOption[LYNX_DRIVES] = { NULL };
static int framesOption = 0,speedOption = -1;
static bool runOption = false;
#ifdef RUNTIME
static const char *romOption = NULL,*wavOption = NULL;
#endif

/**
 * @brief      Read the command line (the runtime's ; the board has none), over the settings.
 */
static void _Options(void) {
    LYNXMACHINE machine = LYNXGetMachine();
    for (int i = 0;i < COMArgumentCount();i++) {
        char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-48k") == 0 || strcmp(option,"-set1") == 0) machine = LYNX_48K_SET1;
        if (strcmp(option,"-set2") == 0) machine = LYNX_48K_SET2;
        if (strcmp(option,"-96k") == 0) machine = LYNX_96K_ONLY;
        if (strcmp(option,"-black") == 0) lynxConfig.showBlanking = false;
        if (strcmp(option,"-padkeys") == 0) lynxConfig.padKeys = true;
        if (strcmp(option,"-run") == 0) runOption = true;
        if (value == NULL) continue;
        if (strcmp(option,"-load") == 0) tapeOption = value;
        if (strcmp(option,"-disk") == 0 || strcmp(option,"-disk0") == 0) diskOption[0] = value;
        if (strcmp(option,"-disk1") == 0) diskOption[1] = value;
        if (strcmp(option,"-type") == 0) typeOption = value;
        if (strcmp(option,"-speed") == 0) speedOption = (strcasecmp(value,"max") == 0) ? 0 : atoi(value);
        if (strcmp(option,"-frames") == 0) framesOption = atoi(value);
        if (strcmp(option,"-screenshot") == 0) screenshot = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        #ifdef RUNTIME
        if (strcmp(option,"-rom") == 0) romOption = value;
        if (strcmp(option,"-wav") == 0) wavOption = value;
        #endif
    }
    if (machine != LYNXGetMachine()) LYNXSetMachine(machine);
}

/**
 * @brief      Text from the command line, with \\n made a new line.
 */
static void _Unescape(char *out,const char *in,int size) {
    int n = 0;
    while (*in != '\0' && n < size - 1) {
        if (in[0] == '\\' && in[1] == 'n') { out[n++] = '\n';in += 2; }
        else out[n++] = *in++;
    }
    out[n] = '\0';
}

#ifdef RUNTIME
/**
 * @brief      -rom : another ROM, for the machine chosen.
 */
static void _OtherROM(void) {
    static uint8_t rom[LYNX_ROM_SIZE];
    FILE *f = fopen(romOption,"rb");
    const int n = (f != NULL) ? fread(rom,1,LYNX_ROM_SIZE,f) : 0;
    if (f != NULL) fclose(f);
    if (n < 0x2000) { LOG("%s is not a Lynx ROM",romOption);return; }
    LYNXSetROM(LYNXGetMachine(),rom,n);
    LYNXStart();
}
#endif

/**
 * @brief      Save the display, for -screenshot : a PPM file, red, green and blue bytes (the
 *             frame buffer is blue, green, red).
 *
 * @return     false if it can't be.
 */
static bool _SavePicture(void) {
    FILE *f = fopen(screenshot,"wb");
    if (f == NULL) { LOG("Can't write %s",screenshot);return false; }
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

/**
 * @brief      Save memory, for -dump : all of it, whatever is paged, and the registers.
 *
 * @return     false if it can't be.
 */
static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (uint32_t a = 0;a < 0x10000;a++) fputc(LYNXReadPhysical(a),f);
    for (uint32_t a = 0x10000;a < 0x14000;a++) fputc(LYNXReadPhysical(a),f);
    for (uint32_t a = 0x20000;a < 0x24000;a++) fputc(LYNXReadPhysical(a),f);
    const uint16_t r[] = { z80.af.w,z80.bc.w,z80.de.w,z80.hl.w,z80.ix.w,z80.iy.w,z80.sp.w,z80.pc,LYNXGetVideoLatch() };
    fwrite(r,1,sizeof(r),f);
    return fclose(f) == 0;
}

/**
 * @brief      Get its ROMs, from the storage : it waits until they are all there.
 *
 * @return     false if they never will be, or it is being closed.
 */
static bool _LoadROMs(void) {
    CTLSetWaiting(true);
    if (!ROMLoad("camputers-lynx",romFiles,CTLUpdate)) return false;
    CTLSetWaiting(false);
    return true;
}

/**
 * @brief      The 96K's DOS, if it is there : /systems/roms/camputers-lynx/lynxdos.rom. Without it there are no disks.
 */
static void _LoadDOS(void) {
    static uint8_t dos[LYNX_DOS_SIZE];
    int32_t h = STGIsAvailable() ? FSOpenMode(STG_ROMS "camputers-lynx/lynxdos.rom",FSMODE_READ) : -1;
    #ifdef RUNTIME
    if (h < 0) h = FSOpenMode("/build/roms/camputers-lynx/lynxdos.rom",FSMODE_READ);
    #endif
    if (h < 0) return;
    if (FSRead(h,dos,LYNX_DOS_SIZE) == LYNX_DOS_SIZE) LYNXSetDOS(dos);
    FSClose(h);
}

/**
 * @brief      Run the Lynx.
 *
 * @return     Never returns on the board.
 */
int MAINPROGRAM(void) {
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    STGInitialise();
    if (!_LoadROMs()) return 1;
    static const CTLMENU menu = { MEN_ROWS,MEN_COLUMNS,MENIsOpen,MENGetSelected,MENGetText };
    CTLSetMenu(&menu);INPInitialise();
    for (int i = 0;i < LYNX_MACHINES;i++) LYNXSetROM((LYNXMACHINE)i,romFiles[i].data,romFiles[i].size);
    _LoadDOS();
    LYNXInitialise();
    SETLoad();
    _Options();
    if (speedOption >= 0) LYNXSetSpeed(speedOption);
    #ifdef RUNTIME
    if (romOption != NULL) _OtherROM();
    if (wavOption != NULL) LYNXRecordSound(wavOption);
    #endif
    for (int i = 0;i < LYNX_DRIVES;i++) {
        if (diskOption[i] != NULL && !LYNXDiskInsert(i,diskOption[i])) LOG("%s isn't a disk",diskOption[i]);
    }
    if (tapeOption != NULL) LYNXTapeStart(tapeOption,runOption);
    #ifdef CPU_DEBUGGER
    DBGSetMachine(LYNXPeek,LYNXDebugInfo,LYNXReset);
    DBGSetIdle(CTLUpdate);                                                          // Commands work in the debugger too.
    #endif
    LOG("Camputers Lynx %s : Print Screen the menu, Scroll Lock the debugger",LYNXMachineName(LYNXGetMachine()));
    LYNXStartClock();
    while (COMAppRunning()) {
        CTLUpdate();                                                                // Commands from control.py
        if (MENUpdate()) { COMUpdate();continue; }                                  // It is open : the Lynx is stopped
        INPUpdate();
        const int next = LYNXGetFrameCount() + 1;
        if (framesOption > 0 && next >= framesOption) LYNXDrawNextFrame();
        const bool frame = LYNXUpdate();
        if (frame && typeOption != NULL && tapeOption == NULL && LYNXIsReady()) {
            static char text[512];
            _Unescape(text,typeOption,sizeof(text));
            LYNXTypeText(text);typeOption = NULL;
        }
        if (frame && framesOption > 0 && next >= framesOption) break;
        COMUpdate();
    }
    LYNXDiskSave();
    LYNXRecordSoundEnd();
    if (screenshot != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
