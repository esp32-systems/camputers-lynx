// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_tape.c
//      Purpose :   Tapes : .tap images, as the ROM's tape routines (trapped) see them.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .tap is what the tape holds without the leaders, one file after another :
//
//           "NAME"
//           B  length (2)  the program  run (2 : 0, it doesn't start itself)  a byte more
//           M  length (2)  address (2)  the code  their sum  E  run address (2)
//                                                 or N : another M block follows
//
//      Some have the leader's $A5 left in, or bytes over at the end. Blocks of other kinds (the
//      Level 9 adventures' A) are for a program's own loader, and go to the end of the image.
//      A tape in parts, "name (1).tap", "name (2).tap", is read as one.
//
//      SAVE writes saved/<name>.tap, which is then the tape in ; LOAD "name" looks there if the
//      name is not on the tape in. So the images given are never written to.
//

#include <stdlib.h>
#include <ctype.h>
#include "storage_module.h"
#include "lynx_local.h"

#define MAX_TAPE        (0x40000)
#define MAX_BLOCKS      (128)
#define MAX_SAVE        (0x10400)
#define LEADER          (256)                                                       // $00s before a block
#ifdef RUNTIME
#define SAVE_DIRECTORY  "/saved"
#else
#define SAVE_DIRECTORY  "/software/camputers-lynx/saved"                            // The rest of the card is for other things.
#endif
#define TOP_48K         (0xA000)                                                    // The end of a 48K's user RAM
#define BASIC_START     (0x6700)                                                    // BASIC programs are above here

typedef struct { int start;bool isName; } BLOCK;

static uint8_t *tape = NULL;                                                        // The image
static int tapeSize = 0,position = 0;
static BLOCK blocks[MAX_BLOCKS];
static int blockCount = 0;
static int current = -1;                                                            // The block being read
static bool needs96K = false;                                                       // It loads where a 48K has no RAM
static int searched = 0;                                                            // Names passed over, looking for one
static int leader = 0,bitsLeft = 0,bitByte;                                         // In the leader, and in a byte
static uint8_t *saving = NULL;                                                      // What is being SAVEd
static int savingSize = 0;

static int _Word(int at) { return (at + 1 < tapeSize) ? tape[at] | (tape[at + 1] << 8) : 0; }

static void _AddBlock(int start,bool isName) {
    if (blockCount < MAX_BLOCKS) { blocks[blockCount].start = start;blocks[blockCount++].isName = isName; }
}

/**
 * @brief      Find the blocks in a part of the image.
 */
static void _Parse(int p,int end) {
    while (p < end) {
        if (tape[p] == 0xA5) { p++;continue; }
        if (tape[p] == '"') {                                                       // A name
            int q = p + 1;
            while (q < end && q < p + 80 && tape[q] != '"') q++;
            _AddBlock(p,true);
            p = q + 1;
            if (p < end && tape[p] == 0xA5) p++;
            if (p >= end) return;
        }
        int length = _Word(p + 1);
        _AddBlock(p,false);
        if (tape[p] == 'B') {
            if (length > TOP_48K - BASIC_START) needs96K = true;
            p += 3 + length;
            if (p + 2 >= end && p < end) {                                          // Cut short : what is there instead of
                for (int i = p;i < end;i++) tape[i] = 0;                            // where to start is not an address.
            }
            p += 3;
        }
        else if (tape[p] == 'M') {
            if (_Word(p + 3) < TOP_48K && _Word(p + 3) + length > TOP_48K) needs96K = true;
            p += 5 + length + 1;
            if (p < end && tape[p] == 'N') { p++;continue; }
            p += 3;
        } else return;                                                              // Not known : all the rest
        while (p < end && tape[p] != '"') p++;                                      // (Bytes over)
    }
}

/**
 * @brief      Read a file, onto the end of the image.
 */
static bool _Read(const char *name) {
    int from = tapeSize,got;
    if (tape == NULL && (tape = malloc(MAX_TAPE)) == NULL) return false;
    int32_t h = STGIsAvailable() ? FSOpen((char *)name) : -1;
    if (h >= 0) {
        while (tapeSize < MAX_TAPE && (got = FSRead(h,tape + tapeSize,MAX_TAPE - tapeSize > 4096 ? 4096 : MAX_TAPE - tapeSize)) > 0) tapeSize += got;
        FSClose(h);
    } else {
        #ifdef RUNTIME                                                              // On the PC, a file anywhere
        FILE *f = fopen(name,"rb");
        if (f == NULL) return false;
        tapeSize += fread(tape + tapeSize,1,MAX_TAPE - tapeSize,f);
        fclose(f);
        #else
        return false;
        #endif
    }
    _Parse(from,tapeSize);
    return tapeSize > from;
}

/**
 * @brief      Put a tape in.
 */
bool LYNXTapeInsert(const char *name) {
    char part[FS_MAXFILENAMESIZE+1];
    if (strlen(name) == 0 || strlen(name) > FS_MAXFILENAMESIZE) return false;
    strcpy(part,name);                                                              // (It may be lynxConfig.tape.)
    LYNXTapeEject();
    if (!_Read(part)) { LOG("No tape in %s",part);return false; }
    strcpy(lynxConfig.tape,part);
    for (char *p = strrchr(part,'(');p != NULL && p > part;) {                      // "(1)" : and those after it
        if (isdigit((unsigned char)p[1]) && p[2] == ')') {
            while (p[1] < '9') { p[1]++;if (!_Read(part)) break; }
            break;
        }
        do p--; while (p > part && *p != '(');                                      // (It may be before "(96k)".)
    }
    LOG("Tape : %s, %d blocks",lynxConfig.tape,blockCount);
    return true;
}

void LYNXTapeEject(void) {
    tapeSize = position = blockCount = searched = 0;current = -1;needs96K = false;
    leader = bitsLeft = 0;
    lynxConfig.tape[0] = '\0';
}

/**
 * @brief      Put a tape in, start the Lynx as the model it needs, and load its first program.
 *
 * @param[in]  run  And run it
 */
bool LYNXTapeStart(const char *name,bool run) {
    if (!LYNXTapeInsert(name)) return false;
    if (LYNXTapeNeeds96K()) lynxConfig.model = LYNX_96K;
    LYNXStart();
    LYNXTapeAutoLoad(run);
    return true;
}

/**
 * @return     true if the tape is for the 96K : by its name, or what it loads.
 */
bool LYNXTapeNeeds96K(void) {
    return needs96K || strstr(lynxConfig.tape,"96k") != NULL || strstr(lynxConfig.tape,"96K") != NULL;
}

/**
 * @brief      What to type to load the tape's first program.
 *
 * @param[in]  run  And run it, if it doesn't start itself
 */
bool LYNXTapeCommand(char *buffer,int size,bool run) {
    for (int i = 0;i + 1 < blockCount;i++) {
        if (!blocks[i].isName) continue;
        char name[81];
        int n = 0,p = blocks[i].start + 1,b = blocks[i + 1].start;
        while (p < tapeSize && n < 80 && tape[p] != '"') name[n++] = tape[p++];
        name[n] = '\0';
        bool code = (tape[b] == 'M');
        bool starts = code || _Word(b + 3 + _Word(b + 1)) != 0;
        snprintf(buffer,size,"%sLOAD \"%s\"\n%s",code ? "M" : "",name,(run && !starts) ? "RUN\n" : "");
        current = i - 1;searched = 0;                                               // Wound to there
        return true;
    }
    return false;
}

static bool _SameName(int at,const char *name) {
    int n = strlen(name);
    return at + n + 1 < tapeSize && memcmp(tape + at + 1,name,n) == 0 && tape[at + 1 + n] == '"';
}

//
//      saved/<name>.tap, without what a file name can't have.
//
static void _SavedName(char *file,const char *name) {
    strcpy(file,SAVE_DIRECTORY "/");
    char *p = file + strlen(file);
    for (int i = 0;name[i] != '\0' && i < 60;i++) {
        unsigned char c = tolower((unsigned char)name[i]);
        *p++ = (c < ' ' || c > '~' || strchr("\\/:*?\"<>|",c) != NULL || (i == 0 && c == '.')) ? '_' : c;
    }
    strcpy(p,".tap");
}

/**
 * @brief      LOAD "name" : if it isn't on the tape in, but has been saved, put that in.
 */
void TAPEFind(const char *name) {
    searched = 0;
    if (name[0] == '\0') return;
    for (int i = 0;i < blockCount;i++) {
        if (blocks[i].isName && _SameName(blocks[i].start,name)) return;
    }
    char file[FS_MAXFILENAMESIZE+1];
    _SavedName(file,name);
    int32_t h = STGIsAvailable() ? FSOpen(file) : -1;
    if (h < 0) return;
    FSClose(h);
    LYNXTapeInsert(file);
}

/**
 * @brief      On to the next block (the ROM is looking for a leader).
 *
 * @param[in]  wantName  It wants a name : others are passed, and the tape is wound back
 *                       at its end.
 *
 * @return     false if there isn't one : once round the tape, for a name.
 */
bool TAPESync(bool wantName) {
    if (!wantName) searched = 0;
    for (int tries = 0;tries <= blockCount;tries++) {
        if (++current >= blockCount) {
            current = -1;
            if (!wantName) return false;
            continue;
        }
        if (wantName && !blocks[current].isName) continue;
        if (wantName && ++searched > blockCount) break;
        position = blocks[current].start;
        leader = bitsLeft = 0;
        return true;
    }
    return false;
}

/**
 * @brief      The next byte on the tape : after a block, the leader ($00s), $A5 and the next.
 *
 * @return     -1 at the end of the tape
 */
static int _NextByte(void) {
    STGLoading();
    int next = current + 1;
    int end = (next < blockCount) ? blocks[next].start : tapeSize;
    if (current < 0) position = end;
    if (position < end) return tape[position++];
    if (next >= blockCount) return -1;
    if (leader++ < LEADER) return 0x00;
    leader = 0;
    current = next;position = blocks[current].start;
    return 0xA5;
}

uint8_t TAPERead(void) {
    int n = _NextByte();
    bitsLeft = 0;
    return (n < 0) ? 0 : n;
}

int TAPEReadBit(void) {
    if (bitsLeft == 0) {
        if ((bitByte = _NextByte()) < 0) return -1;
        bitsLeft = 8;
    }
    return (bitByte >> --bitsLeft) & 1;                                             // Bit 7 is first
}

// *******************************************************************************************
//
//                                          Saving
//
// *******************************************************************************************

void TAPEWriteLeader(void) {
    if (saving == NULL) saving = malloc(MAX_SAVE);
}

void TAPEWrite(uint8_t data) {
    if (saving != NULL && savingSize < MAX_SAVE) saving[savingSize++] = data;
}

/**
 * @brief      The tape stops : write what was saved.
 */
void TAPEStop(void) {
    if (savingSize > 0) {
        char name[64] = "untitled",file[FS_MAXFILENAMESIZE+1];
        if (saving[0] == '"') {
            int n = 0;
            while (n < 63 && n + 1 < savingSize && saving[n + 1] != '"') { name[n] = saving[n + 1];n++; }
            name[n] = '\0';
        }
        _SavedName(file,name);
        int32_t h = -1;
        if (STGIsAvailable()) {
            if (sizeof(SAVE_DIRECTORY) > 8) FSCreateDirectory("/software"),FSCreateDirectory("/software/camputers-lynx");
            FSCreateDirectory(SAVE_DIRECTORY);                                      // (It may be there already.)
            if (FSCreate(file) >= 0) h = FSOpen(file);
        }
        bool ok = (h >= 0) && FSWrite(h,saving,savingSize) == savingSize;
        if (h >= 0 && FSClose(h) < 0) ok = false;
        if (ok) LYNXTapeInsert(file); else LOG("Can't write %s",file);
    }
    free(saving);saving = NULL;savingSize = 0;
}
