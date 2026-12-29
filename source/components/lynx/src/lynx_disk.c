// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_disk.c
//      Purpose :   The 96K's DOS expansion pack : its FD1793, its ROM, and the disks' files
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      From documents/development/hardware.md 3.6. The FD1793 is read at $50-$53 and written at $54-$57. $58 has the drive
//      (bits 0-1), the side (2), the motor (3), and whether the ROM at $E000 is out (4). Nothing interrupts : DOS looks at the
//      status for each byte.
//
//      Disks are double density, with 10 sectors of 512 bytes on a track, numbered from 1. A file (.ldf) is only the sectors :
//      200K is 40 tracks of one side, and 800K is 80 of two, each track's side 0 and then its side 1.
//

#include "lynx_local.h"
#include "wd1793_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define TRACK_SIZE      (6250)
#define SECTORS         (10)
#define SECTOR_SIZE     (512)
#define SECTORS_SIZE    (SECTORS * SECTOR_SIZE)
#define SMALL           (40 * SECTORS_SIZE)
#define LARGE           (160 * SECTORS_SIZE)
#define GAP             (24)
#define SAVE_FRAMES     (50)                                                        // After it is quiet
#define ROM_OUT         (0x10)                                                      // Port $58

static FDC fdc;
static uint8_t rom[LYNX_DOS_SIZE];
static bool hasROM = false;
static uint8_t latch;
static bool isConnected = false;                                                     // The pack : from when a disk goes in
static char where[LYNX_DRIVES][FS_MAXFILENAMESIZE+1];

void LYNXSetDOS(const uint8_t *data) { hasROM = data != NULL;if (hasROM) memcpy(rom,data,sizeof(rom)); }
bool LYNXHasDOS(void) { return hasROM; }
const char *LYNXDiskName(int drive) { return where[drive]; }
bool LYNXDiskIsBusy(void) { return FDCIsBusy(&fdc); }

/**
 * @brief      The ROM, if it is there now. It covers RAM that some of the 96K's tapes use (Jet Set Willy), so without a disk
 *             the pack isn't connected.
 */
const uint8_t *DSKGetROM(void) { return (hasROM && isConnected && !(latch & ROM_OUT)) ? rom : NULL; }

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

// *******************************************************************************************
//
//                                          Tracks
//
// *******************************************************************************************

static uint8_t *_Fill(uint8_t *p,uint8_t d,int count) { memset(p,d,count);return p + count; }

static uint8_t *_EndBlock(const uint8_t *from,uint8_t *p) {                         // Its CRC, from its mark
    uint16_t crc = 0xFFFF;
    for (;from < p;from++) {
        crc ^= *from << 8;
        for (int i = 0;i < 8;i++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
    *p++ = crc >> 8;*p++ = crc;
    return p;
}

static void _MakeTrack(uint8_t *to,const uint8_t *sectors,int track,int side) {
    uint8_t *p = _Fill(to,0x4E,32),*from;
    for (int n = 0;n < SECTORS;n++) {
        p = _Fill(p,0,12);from = p;p = _Fill(p,0xA1,3);
        *p++ = 0xFE;*p++ = track;*p++ = side;*p++ = n + 1;*p++ = 2;
        p = _EndBlock(from,p);
        p = _Fill(p,0x4E,22);p = _Fill(p,0,12);from = p;p = _Fill(p,0xA1,3);
        *p++ = 0xFB;memcpy(p,sectors + n * SECTOR_SIZE,SECTOR_SIZE);
        p = _EndBlock(from,p + SECTOR_SIZE);
        p = _Fill(p,0x4E,GAP);
    }
    _Fill(p,0x4E,to + TRACK_SIZE - p);
}

static void _TakeTrack(uint8_t *sectors,const uint8_t *b) {                         // Get the sectors back
    int sector = 0;
    for (int i = 0;i + 7 < TRACK_SIZE;i++) {
        if (b[i] != 0xA1 || b[i + 1] != 0xA1 || b[i + 2] != 0xA1) continue;
        if (b[i + 3] == 0xFE) { sector = b[i + 6];i += 7; }
        else if ((b[i + 3] == 0xFB || b[i + 3] == 0xF8) && sector >= 1 && sector <= SECTORS && i + 4 + SECTOR_SIZE <= TRACK_SIZE) {
            memcpy(sectors + (sector - 1) * SECTOR_SIZE,b + i + 4,SECTOR_SIZE);
            i += 3 + SECTOR_SIZE;sector = 0;
        }
    }
}

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

static uint8_t *_Track(const FDCDISK *d,int track,int side) { return d->data + (side * d->tracks + track) * TRACK_SIZE; }

static void _Save(int drive) {
    FDCDISK *d = &fdc.disk[drive];
    bool isChanged = false,ok = true;
    if (d->data == NULL) return;
    for (int i = 0;i < d->tracks * d->sides;i++) isChanged |= d->isChanged[i % d->sides][i / d->sides];
    if (!isChanged) return;
    uint8_t *data = _Allocate(SECTORS_SIZE);
    const int32_t h = (data == NULL) ? -1 : FSOpenMode(where[drive],FSMODE_READ | FSMODE_WRITE);
    for (int i = 0;i < d->tracks * d->sides && h >= 0 && ok;i++) {
        if (!d->isChanged[i % d->sides][i / d->sides]) continue;
        memset(data,0,SECTORS_SIZE);
        _TakeTrack(data,_Track(d,i / d->sides,i % d->sides));
        ok = FSSeek(h,i * SECTORS_SIZE) >= 0 && FSWrite(h,data,SECTORS_SIZE) == SECTORS_SIZE;
    }
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    free(data);
    if (h < 0 || !ok) { LOG("Can't write to %s",where[drive]);d->isProtected = true; }
    memset(d->isChanged,0,sizeof(d->isChanged));
}

/**
 * @brief      Put a disk in, or take it out.
 *
 * @param[in]  name  The file, or NULL for none
 *
 * @return     false if it isn't one : then what was in is still there.
 */
bool LYNXDiskInsert(int drive,const char *name) {
    FDCDISK new = { NULL };
    FSOBJECTINFO info;
    if (name != NULL && name[0] != '\0') {
        if (strlen(name) > FS_MAXFILENAMESIZE || FSStatus((char *)name,&info) != 0 || (info.size != SMALL && info.size != LARGE)) return false;
        new.tracks = (info.size == SMALL) ? 40 : 80;new.sides = (info.size == SMALL) ? 1 : 2;
        new.stop = new.tracks + 1;                                                  // (EXT FORMAT steps it, to see which drive it is.)
        new.trackSize = TRACK_SIZE;new.isProtected = info.isProtected;
        new.data = _Allocate(new.tracks * new.sides * TRACK_SIZE);
        uint8_t *sectors = _Allocate(SECTORS_SIZE);
        const int32_t h = (new.data == NULL || sectors == NULL) ? -1 : FSOpenMode((char *)name,FSMODE_READ);
        bool ok = h >= 0;
        for (int i = 0;i < new.tracks * new.sides && ok;i++) {
            ok = FSRead(h,sectors,SECTORS_SIZE) == SECTORS_SIZE;
            _MakeTrack(_Track(&new,i / new.sides,i % new.sides),sectors,i / new.sides,i % new.sides);
        }
        if (h >= 0) FSClose(h);
        free(sectors);
        if (!ok) { free(new.data);return false; }
    } else name = "";
    _Save(drive);
    if (FDCIsBusy(&fdc)) FDCReset(&fdc);                                            // (It has a pointer to the old one.)
    free(fdc.disk[drive].data);
    fdc.disk[drive] = new;
    snprintf(where[drive],sizeof(where[drive]),"%s",name);
    if (name[0] != '\0' && !isConnected) { isConnected = true;LYNXDiskConnected(); }
    return true;
}

/**
 * @brief      Make an empty disk's file, of 200K. DOS's EXT FORMAT makes it ready to use.
 */
bool LYNXDiskCreate(const char *name) {
    static const uint8_t nothing[SECTOR_SIZE];
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_NEW | FSMODE_WRITE) : -1;
    bool ok = h >= 0;
    for (int i = 0;i < SMALL / SECTOR_SIZE && ok;i++) ok = FSWrite(h,(uint8_t *)nothing,SECTOR_SIZE) == SECTOR_SIZE;
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    return ok;
}

void LYNXDiskSave(void) { for (int i = 0;i < LYNX_DRIVES;i++) _Save(i); }

/**
 * @brief      Each frame : what has been written goes to its file when the disk has been quiet for a second.
 */
void DSKUpdate(void) {
    static int quiet = 0;
    quiet = FDCIsBusy(&fdc) ? 0 : quiet + 1;
    if (quiet == SAVE_FRAMES) LYNXDiskSave();
}

// *******************************************************************************************
//
//                                         The ports
//
// *******************************************************************************************

/**
 * @brief      The pack stays until a reset when its last disk is taken out, as DOS may be running.
 */
void DSKReset(void) {
    LYNXDiskSave();latch = 0;FDCReset(&fdc);
    isConnected = false;
    for (int i = 0;i < LYNX_DRIVES;i++) isConnected = isConnected || where[i][0] != '\0';
}

static int64_t _Now(void) { return (lynxTStates + z80.elapsed) / (LYNX_CLOCK / 1000000); }

uint8_t DSKRead(uint8_t port) { return (port < 0x54) ? FDCRead(&fdc,port & 3,_Now()) : 0xFF; }

void DSKWrite(uint8_t port,uint8_t d) {
    if (port == 0x58) { latch = d;fdc.drive = d & 3;fdc.side = (d >> 2) & 1; }
    else if (port >= 0x54 && port < 0x58) FDCWrite(&fdc,port & 3,d,_Now());
}
