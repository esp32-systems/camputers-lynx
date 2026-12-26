// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_traps.c
//      Purpose :   Places in the ROM where the emulator does the work : keys and tape.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The ROM the CPU runs has ED ED n, which a Z80 ignores, over the first bytes of these
//      routines. All three ROMs have them at the same addresses ; one that isn't as expected is
//      left alone. What a program reads of the ROM is not changed.
//
//      $09BD  Read the keyboard : returns A, 0 if there is nothing. Typed text is given here.
//      $16E5  Wait for a line, at BASIC's prompt ; $16F0, it has come.
//      $0B65  Find the next block on the tape ; $0B85 read a byte (A).
//      $0CD4  Read a bit, into A's bottom (programs' own loaders use it, through $62A3).
//      $0B93  Write a leader ; $0D67 write a byte (A) ; $0CFB stop the tape.
//      $0C26  Find a file : trapped where it is called, as it loops to its second byte.
//

#include "lynx_local.h"

typedef struct { uint16_t address;uint8_t was[3],trap; } PATCH;

static const PATCH patches[] = {
    { 0x09BD,{ 0xE5,0xC5,0xD5 },TRAP_KEY },     { 0x16E5,{ 0xCD,0xBB,0x62 },TRAP_LINE },
    { 0x16F0,{ 0xED,0x73,0xEE },TRAP_ENTERED }, { 0x0B65,{ 0xC5,0x3A,0xA0 },TRAP_SYNC },
    { 0x0CD4,{ 0x01,0x80,0x00 },TRAP_BITIN },
    { 0x0B85,{ 0xC5,0xD5,0x06 },TRAP_BYTEIN },  { 0x0B93,{ 0xC5,0xF5,0xCD },TRAP_LEADER },
    { 0x0D67,{ 0xF5,0xE5,0xD5 },TRAP_BYTEOUT }, { 0x0CFB,{ 0xAF,0xD3,0x87 },TRAP_STOP },
    { 0x0C5A,{ 0xCD,0x26,0x0C },TRAP_LOAD },    { 0x0C87,{ 0xCD,0x26,0x0C },TRAP_LOAD },
    { 0x0C8F,{ 0xCD,0x26,0x0C },TRAP_LOAD },    { 0x3F78,{ 0xCD,0x26,0x0C },TRAP_LOAD },
};

#define NAME_SYNC       (0x0C2E)                                                    // $0B65's return, looking for a name
#define BAD_TAPE        (0x0C81)                                                    // The ROM's "Bad Tape"
#define KEYS            (0x0A76)                                                    // Its key characters, 6 to a row,
#define SHIFTED_KEYS    (0x0ADF)                                                    // and with SHIFT
#define TYPE_SIZE       (4096)

static char typing[TYPE_SIZE];                                                      // To type, from typeFrom
static int typeFrom,typeTo;
static bool waiting;                                                                // BASIC is at its prompt
static int emptyScans;                                                              // Keyboard reads since anything typed
static int framesSinceScan;
static int pressFrames;                                                             // The matrix : this key, frames left
static char pressed;
static int autoLoad;                                                                // LYNXTapeAutoLoad : 1 load, 2 and run

/**
 * @brief      Put the traps in a copy of the ROM.
 */
void LYNXPatchROM(uint8_t *code) {
    for (unsigned i = 0;i < sizeof(patches) / sizeof(patches[0]);i++) {
        uint8_t *p = code + patches[i].address;
        if (memcmp(p,patches[i].was,3) != 0) { LOG("The ROM is not as expected at $%04X",patches[i].address);continue; }
        p[0] = p[1] = 0xED;p[2] = patches[i].trap;
    }
}

void LYNXTrapsReset(void) {
    typeFrom = typeTo = 0;waiting = false;emptyScans = 0;framesSinceScan = 1000;pressFrames = 0;
}

static void _Push(uint16_t v) {
    LYNXPoke(--z80.sp.w,v >> 8);LYNXPoke(--z80.sp.w,v & 0xFF);
}

static uint16_t _Top(void) { return LYNXPeek(z80.sp.w) | (LYNXPeek(z80.sp.w + 1) << 8); }

static void _Return(void) { z80.pc = _Top();z80.sp.w += 2; }

/**
 * @brief      LOAD, MLOAD, VERIFY or APPEND "name" : DE is before the name's first quote.
 */
static void _Load(void) {
    char name[64];
    int n = 0;
    uint16_t a = z80.de.w + 1;
    if (LYNXPeek(a) == '"') a++;
    for (uint8_t c;n < 63 && (c = LYNXPeek(a++)) != '"' && c != 0x0D;) name[n++] = c;
    name[n] = '\0';
    TAPEFind(name);
    _Push(z80.pc);
    z80.pc = 0x0C26;
}

/**
 * @brief      Do a trap. z80.pc is after the three bytes it is in.
 */
void LYNXTrap(int n) {
    switch (n) {
        case TRAP_KEY:
            framesSinceScan = 0;
            if (typeFrom < typeTo && pressFrames == 0) {
                z80.af.w = (typing[typeFrom++] << 8) | 0x00;                        // (NZ : there is a key)
                emptyScans = 0;
                _Return();
                break;
            }
            emptyScans++;
            _Push(z80.hl.w);_Push(z80.bc.w);_Push(z80.de.w);                        // What was there : PUSH HL, BC, DE
            break;
        case TRAP_LINE:
            waiting = true;
            _Push(z80.pc);z80.pc = 0x62BB;                                          // CALL $62BB
            break;
        case TRAP_ENTERED:
            waiting = false;
            LYNXPoke(0x61EE,z80.sp.w & 0xFF);LYNXPoke(0x61EF,z80.sp.w >> 8);        // LD ($61EE),SP (4 bytes)
            z80.pc++;
            break;
        case TRAP_SYNC:
            LYNXOutPort(0x86,12);                                                   // As the ROM does ($0CF2) : $0CFB writes
            if (TAPESync(_Top() == NAME_SYNC)) { z80.af.b.h = 0xA5;_Return(); }     // to the register selected.
            else z80.pc = BAD_TAPE;
            break;
        case TRAP_BYTEIN:  z80.af.b.h = TAPERead();_Return();break;
        case TRAP_BITIN: {
            int bit = TAPEReadBit();
            z80.bc.w = 0x0080;                                                      // What was there : LD BC,$0080
            if (bit < 0) break;                                                     // The tape has ended : the ROM waits for it,
            z80.af.b.h = (z80.af.b.h << 1) | bit;                                   // or ESC.
            _Return();
            break;
        }
        case TRAP_LEADER:  TAPEWriteLeader();_Return();break;
        case TRAP_BYTEOUT: TAPEWrite(z80.af.b.h);_Return();break;
        case TRAP_STOP:
            TAPEStop();
            z80.af.w = 0x0044;LYNXOutPort(0x87,0);                                  // XOR A ; OUT ($87),A
            break;
        case TRAP_LOAD: _Load();break;
    }
}

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

/**
 * @brief      Type text (after any still being typed). \n is RETURN.
 */
void LYNXTypeText(const char *text) {
    memmove(typing,typing + typeFrom,typeTo - typeFrom);
    typeTo -= typeFrom;typeFrom = 0;
    while (*text != '\0' && typeTo < TYPE_SIZE) {
        char c = *text++;
        typing[typeTo++] = (c == '\n') ? '\r' : c;
    }
}

/**
 * @brief      Load the tape's first program, when BASIC is ready (after LYNXStart(), say).
 */
void LYNXTapeAutoLoad(bool run) { autoLoad = run ? 2 : 1; }

int LYNXTypingLeft(void) { return typeTo - typeFrom + (pressFrames > 0 ? 1 : 0); }
bool LYNXIsTyping(void) { return typeFrom < typeTo || pressFrames > 0; }

/**
 * @return     true if BASIC is at its prompt, waiting for a line.
 */
bool LYNXIsReady(void) {
    return waiting && !LYNXIsTyping() && emptyScans >= 2 && framesSinceScan < 10;
}

/**
 * @brief      Each frame : a program that doesn't use the ROM to read the keys (a game) has
 *             them pressed in the matrix instead, after 4 seconds (the ROM can stop for 2, after
 *             a tape).
 */
void LYNXTrapsFrame(void) {
    if (autoLoad != 0 && LYNXIsReady()) {
        char text[128];
        if (LYNXTapeCommand(text,sizeof(text),autoLoad == 2)) LYNXTypeText(text);
        autoLoad = 0;
    }
    framesSinceScan++;
    if (LYNXDiskIsBusy()) framesSinceScan = 0;                                      // (A format takes a long time.)
    if (pressFrames > 0) { pressFrames--;return; }
    if (typeFrom < typeTo && framesSinceScan > 200) { pressed = typing[typeFrom++];pressFrames = 8; }
}

bool LYNXTypedKey(int *row,int *bit,bool *shift) {
    if (pressFrames <= 4) return false;                                             // (Then up, as long.)
    if (pressed == 0x1B) { *row = 0;*bit = 6;*shift = false;return true; }          // ESCAPE isn't in the tables.
    for (int i = 0;i < 120;i++) {
        int n = i % 60;
        if (LYNXRomByte((i < 60 ? KEYS : SHIFTED_KEYS) + n) != (uint8_t)pressed) continue;
        *row = n / 6;*bit = n % 6;*shift = (i >= 60);
        return true;
    }
    return false;
}
