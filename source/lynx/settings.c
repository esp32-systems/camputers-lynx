// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      settings.c
//      Purpose :   Keeps the menu's settings in a file on the storage.
//      Date :      23rd December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file is lynx.cfg : a line for each, its name and a number. A line that isn't known,
//      or a number that can't be, is ignored. It is written when the menu closes, if something was
//      changed. The command line's options are used after it is read, and aren't kept.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "lynx_module.h"
#include "storage_module.h"

#ifdef RUNTIME
#define FILE_NAME       "/lynx.cfg"
#else
#define FILE_NAME       "/software/camputers-lynx/lynx.cfg"                         // The rest of the card is for other things.
#endif
#define FILE_SIZE       (1024)                                                      // The most that is read

static int _GetMachine(void) { return LYNXGetMachine(); }
static void _SetMachine(int machine) { LYNXSetMachine((LYNXMACHINE)machine); }
static int _GetJoysticks(void) { return lynxConfig.joystick; }
static void _SetJoysticks(int on) { lynxConfig.joystick = (on != 0); }
static int _GetFirst(void) { return lynxConfig.firstStick; }
static void _SetFirst(int which) { lynxConfig.firstStick = which; }
static int _GetPadKeys(void) { return lynxConfig.padKeys; }
static void _SetPadKeys(int on) { lynxConfig.padKeys = (on != 0); }
static int _GetGrey(void) { return lynxConfig.showBlanking; }
static void _SetGrey(int on) { lynxConfig.showBlanking = (on != 0); }

static const struct {
    const char *name;
    int low,high;                                                                   // What it can be
    int (*get)(void);
    void (*set)(int value);
} settings[] = {
    { "machine",0,LYNX_MACHINES - 1,_GetMachine,_SetMachine },                      // 48K, 48K with ROM set 2, 96K
    { "joysticks",0,1,_GetJoysticks,_SetJoysticks },
    { "firststick",0,2,_GetFirst,_SetFirst },                                       // Left, right, both
    { "padkeys",0,1,_GetPadKeys,_SetPadKeys },
    { "greyblanking",0,1,_GetGrey,_SetGrey },
    { "speed",0,LYNX_MAX_SPEED,LYNXGetSpeed,LYNXSetSpeed }                          // Times real speed, 0 for flat out
};

#define SETTINGS        ((int)(sizeof(settings) / sizeof(settings[0])))

/**
 * @brief      Read the settings, if there are any. The storage must have been started.
 */
void SETLoad(void) {
    char data[FILE_SIZE+1],name[16];
    int value;
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
        if (strncmp(line,"tape ",5) == 0) { LYNXTapeInsert(line + 5);continue; }   // The one that was in
        if (strncmp(line,"disk",4) == 0 && line[4] >= '0' && line[4] < '0' + LYNX_DRIVES && line[5] == ' ') { LYNXDiskInsert(line[4] - '0',line + 6);continue; }
        if (sscanf(line,"%15s %d",name,&value) != 2) continue;
        for (int i = 0;i < SETTINGS;i++) {
            if (strcmp(name,settings[i].name) == 0 && value >= settings[i].low && value <= settings[i].high) settings[i].set(value);
        }
    }
}

/**
 * @brief      Write the settings.
 *
 * @return     false if they can't be.
 */
bool SETSave(void) {
    char data[FILE_SIZE];
    int size = 0;
    for (int i = 0;i < SETTINGS;i++) size += snprintf(data + size,sizeof(data) - size,"%s %d\n",settings[i].name,settings[i].get());
    if (lynxConfig.tape[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"tape %s\n",lynxConfig.tape);
    for (int i = 0;i < LYNX_DRIVES;i++) {
        if (LYNXDiskName(i)[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"disk%d %s\n",i,LYNXDiskName(i));
    }
    #ifndef RUNTIME
    if (STGIsAvailable()) FSCreateDirectory("/software"),FSCreateDirectory("/software/camputers-lynx");
    #endif
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0) return false;
    bool ok = FSWrite(h,data,size) == size;
    return FSClose(h) >= 0 && ok;
}
