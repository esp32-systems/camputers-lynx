// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_config.c
//      Purpose :   What is chosen, kept in lynx.cfg on the storage.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Lines of name=value. A line it doesn't know is ignored.
//

#include <stdlib.h>
#include "lynx_local.h"

#define FILENAME "lynx.cfg"

LYNXCONFIG lynxConfig = { LYNX_48K,1,true,false,false,true,"" };

static void _Set(const char *name,const char *value) {
    int n = atoi(value);
    if (strcmp(name,"model") == 0) lynxConfig.model = (n == 96) ? LYNX_96K : LYNX_48K;
    if (strcmp(name,"romset") == 0) lynxConfig.romSet = (n == 2) ? 2 : 1;
    if (strcmp(name,"joystick") == 0) lynxConfig.joystick = (n != 0);
    if (strcmp(name,"padkeys") == 0) lynxConfig.padKeys = (n != 0);
    if (strcmp(name,"fast") == 0) lynxConfig.fast = (n != 0);
    if (strcmp(name,"showblanking") == 0) lynxConfig.showBlanking = (n != 0);
    if (strcmp(name,"tape") == 0) snprintf(lynxConfig.tape,sizeof(lynxConfig.tape),"%s",value);
}

void LYNXConfigLoad(void) {
    char text[1024];
    int32_t h = STGIsAvailable() ? FSOpen(FILENAME) : -1;
    if (h < 0) return;
    int32_t n = FSRead(h,text,sizeof(text) - 1);
    FSClose(h);
    text[n > 0 ? n : 0] = '\0';
    for (char *line = strtok(text,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
        char *equals = strchr(line,'=');
        if (equals != NULL) { *equals = '\0';_Set(line,equals + 1); }
    }
}

void LYNXConfigSave(void) {
    char text[1024];
    if (!STGIsAvailable()) return;
    int n = snprintf(text,sizeof(text),"model=%d\nromset=%d\njoystick=%d\npadkeys=%d\nfast=%d\nshowblanking=%d\ntape=%s\n",
            lynxConfig.model == LYNX_96K ? 96 : 48,lynxConfig.romSet,lynxConfig.joystick,lynxConfig.padKeys,
            lynxConfig.fast,lynxConfig.showBlanking,lynxConfig.tape);
    int32_t h = (FSCreate(FILENAME) < 0) ? -1 : FSOpen(FILENAME);
    if (h < 0) { LOG("Can't write %s",FILENAME);return; }
    FSWrite(h,text,n);
    FSClose(h);
}
