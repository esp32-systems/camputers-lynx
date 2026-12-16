// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_menu.c
//      Purpose :   The menu (F12) and the tape list (F7). The design is the QL emulator's.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      F12 opens the menu over the Lynx's screen, and the Lynx stops (and is silent) while it
//      is open :
//
//          Tape                What is in. ENTER chooses, DELETE takes it out.
//          Model               48K with ROM set 1 or 2, or 96K : if changed, the Lynx is
//                              restarted as that when the menu closes.
//          Speed               A Lynx's, or unlimited (flat out).
//          Joysticks           Whether the Joystick Interface is fitted.
//          Pad keys            Gamepad 1 presses the cursor keys and space.
//          Blanking            What VSEL's blanking is shown as : grey, or black (a Lynx's).
//          Reset               Reset the Lynx
//
//          Up, down            Move
//          Left, right         Change the setting
//          ENTER               Choose (a tape, or reset)
//          R                   Reset
//          ESC, F12            Close it
//
//      Choosing a tape lists the directories and .tap files on the storage, from where the
//      tape in is. Up, down, Page Up, Page Down move ; ENTER goes into a directory, or puts
//      the tape in, restarts the Lynx and loads and runs its first program (as a 96K, if it
//      needs one) ; right only puts it in ; ESC goes back.
//
//      F7 opens that list alone : ESC closes it.
//
//      Each change is kept in lynx.cfg (lynx_config.c). It is drawn with the ROM's own font.
//      The commit the emulator was built from (commit.cmake) is in the frame, bottom right.
//

#include <strings.h>
#include "lynx_local.h"
#include "usb_keycodes.h"
#include "commit.h"                                                                 // BUILD_COMMIT (made by the build)
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define COLUMNS         (48)                                                        // Characters across
#define ROWS            (21)                                                        // and down
#define LIST_TOP        (3)                                                         // The list of files : its rows
#define LIST_ROWS       (15)
#define CHAR_W          (6)                                                         // The ROM's font
#define CHAR_H          (10)
#define FONT            (0x0094)                                                    // 10 bytes a character, from code 0
#define SCALE           (3)                                                         // Pixel size
#define BOX_WIDTH       ((COLUMNS + 2) * CHAR_W * SCALE)                            // With a character's border
#define BOX_HEIGHT      ((ROWS + 2) * CHAR_H * SCALE)
#define BOX_X           ((DSP_WIDTH - BOX_WIDTH) / 2)
#define BOX_Y           ((DSP_HEIGHT - BOX_HEIGHT) / 2)
#define MAX_ENTRIES     (512)

#define COLOUR_BORDER   (0xC00000)
#define COLOUR_PAPER    (0x000000)
#define COLOUR_INK      (0xFFFFFF)
#define COLOUR_TITLE    (0x00E000)

enum { ITEM_TAPE,ITEM_MODEL,ITEM_SPEED,ITEM_JOYSTICKS,ITEM_PADKEYS,ITEM_BLANKING,ITEM_RESET,ITEMS };
enum { CLOSED,MENU,FILES };

typedef struct {
    char name[FS_MAXFILENAMESIZE+1];
    bool isDirectory;
} ENTRY;

static int page = CLOSED;                                                           // What is shown
static bool popup = false;                                                          // The files, from F7
static bool restart = false;                                                        // Another model or a tape : at closing
static bool releasing = false;                                                      // Closed : waiting for the keys to go up
static int item = 0;                                                                // The menu's item
static char directory[FS_MAXFILENAMESIZE+1] = "/";                                  // The directory shown
static ENTRY *entries = NULL;
static int entryCount,selected,top;
static bool wasDown[256];
static bool dirty;                                                                  // A key pressed : draw it again
static char text[ROWS][COLUMNS+1];                                                  // What is shown
static bool inverse[ROWS];                                                          // Rows shown reversed

// *******************************************************************************************
//
//                                      The directory
//
// *******************************************************************************************

static int _Compare(const void *a,const void *b) {
    const ENTRY *ea = a,*eb = b;
    if (ea->isDirectory != eb->isDirectory) return ea->isDirectory ? -1 : 1;
    return strcasecmp(ea->name,eb->name);
}

static bool _IsTape(const char *name) {
    int n = strlen(name);
    return n > 4 && strcasecmp(name + n - 4,".tap") == 0;
}

static void _Add(const char *name,bool isDirectory) {
    strcpy(entries[entryCount].name,name);
    entries[entryCount++].isDirectory = isDirectory;
}

//
//      Read the directory : "(empty)", then ".." and the directories, then the tapes.
//
static void _ReadDirectory(void) {
    entryCount = 0;
    _Add("(empty)",false);
    if (strcmp(directory,"/") != 0) _Add("..",true);
    int first = entryCount;
    int32_t h = FSOpenDirectory(directory);
    if (h >= 0) {
        FSOBJECTINFO info;
        int32_t e;
        while (entryCount < MAX_ENTRIES && ((e = FSReadDirectory(h,&info)) == 0 || e == FSERR_BADNAME)) {
            if (e != 0 || info.name[0] == '.') continue;
            if (!info.isDirectory && !_IsTape(info.name)) continue;
            _Add(info.name,info.isDirectory);
        }
        FSCloseDirectory(h);
    }
    qsort(entries + first,entryCount - first,sizeof(ENTRY),_Compare);
    selected = (entryCount > 1) ? 1 : 0;top = 0;
}

static void _Select(const char *name) {
    for (int i = 1;i < entryCount;i++) {
        if (strcasecmp(entries[i].name,name) == 0) selected = i;
    }
}

//
//      Start where the tape in is, or where it was last.
//
static void _StartAt(void) {
    const char *tape = lynxConfig.tape,*slash = strrchr(tape,'/');
    if (slash != NULL && slash != tape) {
        int n = slash - tape;
        directory[0] = '\0';
        if (tape[0] != '/') strcpy(directory,"/");
        strncat(directory,tape,n);
    } else if (tape[0] != '\0') strcpy(directory,"/");
    _ReadDirectory();
    if (tape[0] != '\0') _Select(slash != NULL ? slash + 1 : tape);
}

// *******************************************************************************************
//
//                                          Drawing
//
// *******************************************************************************************

static void _Print(int row,const char *s) {
    memset(text[row],' ',COLUMNS);text[row][COLUMNS] = '\0';
    int n = strlen(s);
    memcpy(text[row],s,n > COLUMNS ? COLUMNS : n);
}

//
//      A character, from the ROM's font : 6 pixels in bits 5-0. col and row count from
//      inside the border (-1 is the border).
//
static void _DrawCharacter(uint8_t *fb,int col,int row,char c,uint32_t ink,uint32_t paper) {
    if (c < 0x20 || c > 0x7E) c = '?';
    int x = BOX_X + (col + 1) * CHAR_W * SCALE,y = BOX_Y + (row + 1) * CHAR_H * SCALE;
    for (int line = 0;line < CHAR_H * SCALE;line++) {
        uint8_t bits = LYNXRomByte(FONT + c * CHAR_H + line / SCALE);
        uint8_t *p = fb + (y + line) * DSP_STRIDE + x * DSP_BYTES_PER_PIXEL;
        for (int i = 0;i < CHAR_W * SCALE;i++) {
            uint32_t rgb = (bits & (0x20 >> (i / SCALE))) ? ink : paper;
            *p++ = rgb;*p++ = rgb >> 8;*p++ = rgb >> 16;
        }
    }
}

static const char *_Tape(void) {
    const char *slash = strrchr(lynxConfig.tape,'/');
    return lynxConfig.tape[0] == '\0' ? "-" : slash != NULL ? slash + 1 : lynxConfig.tape;
}

static void _MenuText(void) {
    char line[FS_MAXFILENAMESIZE + 32];                                             // (_Print() cuts it to fit.)
    _Print(0,"Camputers Lynx : tape and settings");
    _Print(1,"");
    for (int i = 0;i < ITEMS;i++) {
        const char *name = "",*value = "";
        switch (i) {
            case ITEM_TAPE:      name = "Tape";value = _Tape();break;
            case ITEM_MODEL:     name = "Model";value = lynxConfig.model == LYNX_96K ? "96K" :
                                                        lynxConfig.romSet == 2 ? "48K, ROM set 2" : "48K, ROM set 1";break;
            case ITEM_SPEED:     name = "Speed";value = lynxConfig.fast ? "unlimited (flat out)" : "4MHz (the Lynx's)";break;
            case ITEM_JOYSTICKS: name = "Joysticks";value = lynxConfig.joystick ? "Joystick Interface" : "none";break;
            case ITEM_PADKEYS:   name = "Pad keys";value = lynxConfig.padKeys ? "cursor keys and space" : "no";break;
            case ITEM_BLANKING:  name = "Blanking";value = lynxConfig.showBlanking ? "grey" : "black (the Lynx's)";break;
            case ITEM_RESET:     name = "Reset";break;
        }
        int row = 2 + i + (i > ITEM_TAPE ? 1 : 0);                                  // (A line between.)
        snprintf(line,sizeof(line)," %-10s%s",name,value);
        _Print(row,line);
        inverse[row] = (i == item);
    }
    _Print(3 + ITEM_TAPE,"");
    for (int row = 3 + ITEMS;row < ROWS - 3;row++) _Print(row,"");
    _Print(ROWS - 3,"LEFT RIGHT change the setting");
    _Print(ROWS - 2,"ENTER choose  DELETE take tape out  R reset");
    _Print(ROWS - 1,"ESC or F12 close");
}

static void _FilesText(void) {
    char line[FS_MAXFILENAMESIZE + 32];
    snprintf(line,sizeof(line),"Tape : %s",_Tape());
    _Print(0,line);
    _Print(1,directory);
    _Print(2,"");
    if (selected < top) top = selected;
    if (selected >= top + LIST_ROWS) top = selected - LIST_ROWS + 1;
    for (int i = 0;i < LIST_ROWS;i++) {
        int n = top + i;
        line[0] = '\0';
        if (n < entryCount) snprintf(line,sizeof(line)," %s%s",entries[n].name,entries[n].isDirectory ? "/" : "");
        _Print(LIST_TOP + i,line);
        inverse[LIST_TOP + i] = (n == selected && n < entryCount);
    }
    _Print(ROWS - 3,"");
    _Print(ROWS - 2,"ENTER load and run  RIGHT only put it in");
    _Print(ROWS - 1,popup ? "ESC close" : "ESC back");
}

//
//      The frame, with the commit the emulator was built from in its bottom edge, right
//      justified : drawn when it is opened, and then all the rows are.
//
static void _DrawFrame(uint8_t *fb) {
    DSPFillRect(BOX_X,BOX_Y,BOX_WIDTH,BOX_HEIGHT,COLOUR_BORDER);
    const char *commit = BUILD_COMMIT;
    int start = COLUMNS + 1 - (int)strlen(commit);
    for (int i = 0;commit[i] != '\0' && start > 0;i++) _DrawCharacter(fb,start + i,ROWS,commit[i],COLOUR_PAPER,COLOUR_BORDER);
    DSPFlush(BOX_Y,BOX_HEIGHT);
}

//
//      Draw what has changed. The display shows the frame buffer as it is written, so only
//      the rows that are different are drawn, each over the old one : nothing is cleared
//      first, which would flash.
//
static void _Draw(bool all) {
    static char shownText[ROWS][COLUMNS+1];                                         // What is on the display
    static bool shownInverse[ROWS];
    memset(inverse,0,sizeof(inverse));
    if (page == MENU) _MenuText(); else _FilesText();
    uint8_t *fb = DSPGetFrameBuffer();
    if (fb == NULL) return;
    if (all) _DrawFrame(fb);
    for (int row = 0;row < ROWS;row++) {
        if (!all && inverse[row] == shownInverse[row] && strcmp(text[row],shownText[row]) == 0) continue;
        uint32_t ink = (row == 0) ? COLOUR_TITLE : COLOUR_INK,paper = COLOUR_PAPER;
        if (inverse[row]) { uint32_t t = ink;ink = paper;paper = t; }
        for (int col = 0;col < COLUMNS;col++) _DrawCharacter(fb,col,row,text[row][col],ink,paper);
        DSPFlush(BOX_Y + (row + 1) * CHAR_H * SCALE,CHAR_H * SCALE);
        strcpy(shownText[row],text[row]);shownInverse[row] = inverse[row];
    }
}

// *******************************************************************************************
//
//                                      Keys and choosing
//
// *******************************************************************************************

static bool _Pressed(uint8_t key) {                                                 // Newly down
    bool down = KBDIsUSBKeyDown(key);
    bool pressed = down && !wasDown[key];
    wasDown[key] = down;
    dirty |= pressed;
    return pressed;
}

static bool _AnyKeyDown(void) {
    for (int i = 4;i < 256;i++) if (KBDIsUSBKeyDown(i)) return true;                // (0-3 : none, errors.)
    return false;
}

static void _Close(void) {
    page = CLOSED;releasing = true;
    if (restart) LYNXStart();
    restart = false;
    SNDMute(false);
    LYNXRedraw();                                                                   // Draw the whole Lynx screen again.
}

static void _Open(int what) {
    page = what;popup = (what == FILES);
    SNDMute(true);
    for (int i = 0;i < 256;i++) wasDown[i] = KBDIsUSBKeyDown(i);                    // Only keys pressed from now.
    if (what == FILES) _StartAt();
    _Draw(true);
}

static void _Eject(void) {
    LYNXTapeEject();
    LYNXConfigSave();
}

static void _ChooseFile(bool run) {
    ENTRY *e = &entries[selected];
    char name[FS_MAXFILENAMESIZE+1];
    if (selected == 0) {                                                            // (empty)
        _Eject();
        if (popup) _Close(); else page = MENU;
        return;
    }
    if (strcmp(e->name,"..") == 0) {                                                // Up a directory, with this one
        char *slash = strrchr(directory,'/');                                       // selected
        strcpy(name,slash + 1);
        if (slash == directory) slash[1] = '\0'; else *slash = '\0';
        _ReadDirectory();
        _Select(name);
        return;
    }
    if (strlen(directory) + strlen(e->name) + 1 > FS_MAXFILENAMESIZE) return;       // (Too long.)
    strcpy(name,directory);
    if (name[strlen(name) - 1] != '/') strcat(name,"/");
    strcat(name,e->name);
    if (e->isDirectory) {                                                           // Into a directory
        strcpy(directory,name);
        _ReadDirectory();
    } else if (LYNXTapeInsert(name)) {                                              // A tape
        if (run) {
            if (LYNXTapeNeeds96K()) lynxConfig.model = LYNX_96K;
            restart = true;
            LYNXTapeAutoLoad(true);
        }
        LYNXConfigSave();
        if (run || popup) _Close(); else page = MENU;
    }
}

static void _ChooseItem(void) {
    if (item == ITEM_TAPE) {
        page = FILES;
        _StartAt();
    } else if (item == ITEM_RESET) {
        LYNXReset();
        _Close();
    }
}

//
//      Change the setting selected, to the one before (-1) or after (1), round and round.
//
static void _ChangeItem(int step) {
    if (item == ITEM_MODEL) {                                                       // Used when the menu closes
        int n = (lynxConfig.model == LYNX_96K) ? 2 : lynxConfig.romSet - 1;
        n = (n + 3 + step) % 3;
        lynxConfig.model = (n == 2) ? LYNX_96K : LYNX_48K;
        if (n < 2) lynxConfig.romSet = n + 1;
        restart = true;
    } else if (item == ITEM_SPEED) lynxConfig.fast = !lynxConfig.fast;
    else if (item == ITEM_JOYSTICKS) lynxConfig.joystick = !lynxConfig.joystick;
    else if (item == ITEM_PADKEYS) lynxConfig.padKeys = !lynxConfig.padKeys;
    else if (item == ITEM_BLANKING) lynxConfig.showBlanking = !lynxConfig.showBlanking;
    else return;
    LYNXConfigSave();
}

static void _MenuKeys(void) {
    if (_Pressed(KEY_UP) && item > 0) item--;
    if (_Pressed(KEY_DOWN) && item < ITEMS - 1) item++;
    if (_Pressed(KEY_DELETE) && item == ITEM_TAPE) _Eject();
    if (_Pressed(KEY_LEFT)) _ChangeItem(-1);
    if (_Pressed(KEY_RIGHT)) _ChangeItem(1);
    if (_Pressed(KEY_ENTER) || _Pressed(KEY_KPENTER)) _ChooseItem();
    if (page == MENU && _Pressed(KEY_R)) { LYNXReset();_Close(); }
    if (page == MENU && (_Pressed(KEY_ESC) || _Pressed(KEY_F12))) _Close();
}

static void _FileKeys(void) {
    if (_Pressed(KEY_UP) && selected > 0) selected--;
    if (_Pressed(KEY_DOWN) && selected < entryCount - 1) selected++;
    if (_Pressed(KEY_PAGEUP)) selected = (selected > LIST_ROWS) ? selected - LIST_ROWS : 0;
    if (_Pressed(KEY_PAGEDOWN)) selected = (selected + LIST_ROWS < entryCount) ? selected + LIST_ROWS : entryCount - 1;
    if (_Pressed(KEY_ENTER) || _Pressed(KEY_KPENTER)) _ChooseFile(true);
    else if (_Pressed(KEY_RIGHT)) _ChooseFile(false);
    if (page == FILES && _Pressed(KEY_ESC)) { if (popup) _Close(); else page = MENU; }
    if (page == FILES && popup && _Pressed(KEY_F7)) _Close();
}

/**
 * @brief      The menu (F12) and the tape list (F7). Call it each time round the main loop.
 *
 * @return     true if one is open : the Lynx should not run.
 */
bool LYNXMenuUpdate(void) {
    if (releasing) {                                                                // So the Lynx doesn't get them.
        releasing = _AnyKeyDown();
        if (releasing) return true;
        for (int i = 0;i < 256;i++) wasDown[i] = false;
    }
    if (page == CLOSED) {
        bool f12 = _Pressed(KEY_F12),f7 = _Pressed(KEY_F7);
        #ifdef CPU_DEBUGGER
        if (DBGIsShowing()) return false;                                           // (F7 is its own there.)
        #endif
        if (!(f12 || f7)) return false;
        if (entries == NULL) entries = malloc(sizeof(ENTRY) * MAX_ENTRIES);
        if (entries == NULL) return false;
        _Open(f12 ? MENU : FILES);
        return true;
    }
    dirty = false;
    if (page == MENU) _MenuKeys(); else _FileKeys();
    if (page != CLOSED && dirty) _Draw(false);
    return true;
}
