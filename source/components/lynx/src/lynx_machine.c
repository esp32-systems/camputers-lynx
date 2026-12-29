// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_machine.c
//      Purpose :   The Lynx : memory, banks, I/O ports, and the Z80 run a line at a time.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      From documents/hardware.md : sections 2 (memory), 3 (ports) and 4 (video). A line is
//      (R0 + 1) characters of the 6845, 16/3 T-states each. In each line :
//
//      -   the CPU's cycles that touch the video RAM need VSEL ; while VSEL is set and the
//          CPU runs, the cells being displayed are blanked (4.2), and are marked for the picture.
//      -   ESEL or DSEL holds the CPU (BUSRQ), except for about 15us after each displayed
//          line ends (ESEL) and 2.2ms after CURSOR (DSEL) (4.1).
//      -   CURSOR raises INT for a character's time (4).
//      -   each opcode fetch has a wait state while the ROMs are read enabled (1).
//
//      The ROM is kept twice : as it is, which is what the CPU reads as data, and with the
//      traps (lynx_traps.c), which is what it runs.
//

#include "lynx_local.h"
#include "usb_keycodes.h"

uint8_t lynxBank1[0x10000];
uint8_t lynxBank2[0x4000];
uint8_t lynxBank3[0x4000];
uint8_t lynxPort80;
uint64_t lynxTimeCPU,lynxTimeVideo,lynxTimeOther,lynxTStates;
LYNXCONFIG lynxConfig = { LYNX_48K,1,true,2,false,true,"" };

static int model;
static uint8_t rom[LYNX_ROM_SIZE];                                                  // As it is
static uint8_t code[LYNX_ROM_SIZE];                                                 // With the traps
static struct { const uint8_t *data;int size; } roms[3];                            // 48K set 1, set 2, 96K
static uint8_t bankLatch;                                                           // Port $7F
static uint8_t dac,dacNext;                                                         // Port $84, bits 0-5

static uint64_t now;                                                                // T-states at the line's start
static uint64_t eselFrom,eselUntil,dselFrom,dselUntil;                              // The BUSRQ windows (absolute T)
static int frameT;                                                                  // T-states in the last frame
static bool starting;                                                               // Flat out until BASIC is ready
static int startFrames;
static uint32_t frameCount = 0;
static bool breakKey;
static const uint8_t *dosROM;                                                       // The 96K's, at $E000, or NULL
static int lineCarry,thirds;                                                        // Into the next line ; a T-state's thirds

#define ESEL_WINDOW     (60)                                                        // 6K8 x 2n2, about 15us
#define DSEL_WINDOW     (8800)                                                      // 22K x 100nF, about 2.2ms

//
//      A 16K bank (4116s) : A13 and A15 are not decoded, A14 picks the 8K half (2.1).
//
static inline uint16_t _Half(uint16_t a) { return (a & 0x1FFF) | ((a & 0x4000) >> 1); }

static inline uint8_t *_Bank1(uint16_t a) {
    return (model == LYNX_96K) ? &lynxBank1[a] : &lynxBank1[_Half(a)];
}

/**
 * @brief      A read : the first enabled of the ROM, user RAM, the video RAM (2.3).
 */
static uint8_t _Read(uint16_t a) {
    if (!(bankLatch & 0x10) && a < LYNX_ROM_SIZE) return rom[a];                    // RDEN0, active low. (The third socket,
                                                                                    // $4000, is $FF on the 48K : not RAM)
    if (a >= 0xE000 && dosROM != NULL && !(bankLatch & 0x10)) return dosROM[a - 0xE000];
    if (!(bankLatch & 0x20)) return *_Bank1(a);                                     // RDEN1, active low
    if ((bankLatch & 0x40) && (lynxPort80 & P80_VSEL)) {                            // RDEN2 : only with VSEL
        if (!(lynxPort80 & P80_BANK2OFF)) return lynxBank2[_Half(a)];
        if (!(lynxPort80 & P80_BANK3OFF)) return lynxBank3[_Half(a)];
    }
    return 0xFF;
}

static uint8_t _Fetch(uint16_t a) {
    return (!(bankLatch & 0x10) && a < LYNX_ROM_SIZE) ? code[a] : _Read(a);
}

/**
 * @brief      A write : to every bank enabled.
 */
static void _Write(uint16_t a,uint8_t d) {
    if (!(bankLatch & 0x01)) *_Bank1(a) = d;                                        // WREN1, active low
    if (lynxPort80 & P80_VSEL) {
        if ((bankLatch & 0x02) && !(lynxPort80 & P80_BANK2OFF)) lynxBank2[_Half(a)] = d;
        if ((bankLatch & 0x04) && !(lynxPort80 & P80_BANK3OFF)) lynxBank3[_Half(a)] = d;
    }
}

/**
 * @brief      IN : the keyboard ($80, the row on A8-A11) and the 6845 ($86, $87).
 */
static uint8_t _In(uint16_t port) {
    uint8_t low = port & 0xFF;
    if (low >= 0x50 && low < 0x58 && model == LYNX_96K) return DSKRead(low);        // The disk pack (3.6)
    if ((low & 0x7E) == 0x7A) return LYNXJoystickRead(low & 1);                     // The Joystick Interface (3.5)
    if ((low & 0xC0) != 0x80) return 0xFF;                                          // IC47 : A7 = 1, A6 = 0
    switch (low & 0x06) {
        case 0x00: return LYNXKeyboardRow((port >> 8) & 0x0F);
        case 0x06: return CRTCRead(low & 1);
    }
    return 0xFF;
}

void LYNXDiskConnected(void) { dosROM = (model == LYNX_96K) ? DSKGetROM() : NULL; }

/**
 * @brief      OUT : the bank latch ($7F), the video latch ($80), the DAC ($84), the 6845.
 */
static void _Out(uint16_t port,uint8_t d) {
    uint8_t low = port & 0xFF;
    if ((low & 0x7F) == 0x7F) { bankLatch = d;return; }
    if (low >= 0x54 && low <= 0x58 && model == LYNX_96K) { DSKWrite(low,d);dosROM = DSKGetROM();return; }
    if ((low & 0xC0) != 0x80) return;
    switch (low & 0x06) {
        case 0x00:                                                                  // Who has the video RAM may change : the
            if ((d ^ lynxPort80) & (P80_VSEL | P80_ESEL | P80_DSEL)) z80.stop = true;    // line is worked out again from here.
            lynxPort80 = d;
            if (!(d & P80_ESEL)) eselUntil = 0;                                     // Off : IC5's monostables are reset,
            if (!(d & P80_DSEL)) dselUntil = 0;                                     // so their windows end.
            break;
        case 0x04:
            if (!(lynxPort80 & P80_CASSETTE)) dacNext = d & 0x3F;             // From when this instruction ends
            if (dacNext != dac) z80.stop = true;
            if (d & 0x80) Z80NMI();                                                 // IC53 (3.4)
            break;
        case 0x06: CRTCWrite(low & 1,d);break;
    }
}

#define Z80_READ(a)     _Read(a)
#define Z80_WRITE(a,d)  _Write(a,d)
#define Z80_FETCH(a)    _Fetch(a)
#define Z80_M1(a)       _Fetch(a)
#define Z80_M1WAIT      ((bankLatch & 0x10) ? 0 : 1)                                // IC71 : only with the ROMs read enabled
#define Z80_TRAP(n)     LYNXTrap(n)
#define Z80_IN(p)       _In(p)
#define Z80_OUT(p,d)    _Out(p,d)
#define Z80_NEXTREG(r,d) { }                                                        // The Z80N's, and what others need
#define Z80_RETN()      { }
#define Z80_RETI()      { }
#define Z80_IM()        { }
#define Z80_ACKNOWLEDGE() (0xFF)                                                    // Nothing drives the bus
#include "z80_execute.h"

#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
int Z80Execute(int cycles) { return DBGExecute(cycles); }
#else
int Z80Execute(int cycles) { return Z80ExecuteInstructions(cycles); }
#endif

/**
 * @brief      Give the machine a ROM, to use when its model (and set) is started.
 *
 * @param[in]  machine  Whose it is
 * @param[in]  image    From $0000 ; it is not copied
 * @param[in]  size     16K, or 20K on the 96K (the 4K extension is mirrored)
 */
void LYNXSetROM(LYNXMACHINE machine,const uint8_t *image,int size) {
    roms[machine].data = image;
    roms[machine].size = (size > LYNX_ROM_SIZE) ? LYNX_ROM_SIZE : size;
}

void LYNXInitialise(void) {
    LYNXSoundInitialise();
    LYNXStart();
}

LYNXMACHINE LYNXGetMachine(void) {
    return (lynxConfig.model == LYNX_96K) ? LYNX_96K_ONLY : (lynxConfig.romSet == 2) ? LYNX_48K_SET2 : LYNX_48K_SET1;
}

void LYNXSetMachine(LYNXMACHINE machine) {
    lynxConfig.model = (machine == LYNX_96K_ONLY) ? LYNX_96K : LYNX_48K;
    if (machine != LYNX_96K_ONLY) lynxConfig.romSet = (machine == LYNX_48K_SET2) ? 2 : 1;
    LYNXStart();
}

const char *LYNXMachineName(LYNXMACHINE machine) {
    static const char *const names[] = { "48K","48K, ROM set 2","96K" };
    return names[machine];
}

/**
 * @brief      Start the model lynxConfig has, as if it was switched on.
 */
void LYNXStart(void) {
    model = lynxConfig.model;
    const int n = LYNXGetMachine();
    memset(rom,0xFF,sizeof(rom));
    if (roms[n].data != NULL) memcpy(rom,roms[n].data,roms[n].size);
    if (model == LYNX_96K && roms[n].size <= 0x5000) memcpy(rom + 0x5000,rom + 0x4000,0x1000); // A 2732 at $4000 (2.2)
    memcpy(code,rom,sizeof(code));
    LYNXPatchROM(code);
    memset(lynxBank1,0,sizeof(lynxBank1));
    memset(lynxBank2,0,sizeof(lynxBank2));
    memset(lynxBank3,0,sizeof(lynxBank3));
    LYNXReset();
}

void LYNXReset(void) {
    bankLatch = 0x00;                                                               // (not reset on the Lynx : 2.3)
    lynxPort80 = 0x00;
    dac = dacNext = 0;
    CRTCReset();
    DSKReset();dosROM = (model == LYNX_96K) ? DSKGetROM() : NULL;
    Z80Reset();
    LYNXTrapsReset();
    eselFrom = eselUntil = dselFrom = dselUntil = 0;
    lineCarry = 0;
    starting = true;startFrames = 0;
}

uint8_t LYNXPeek(uint16_t address) { return _Read(address); }
void LYNXPoke(uint16_t address,uint8_t data) { _Write(address,data); }
void LYNXOutPort(uint16_t port,uint8_t data) { _Out(port,data); }
uint8_t LYNXInPort(uint16_t port) { return _In(port); }
uint8_t LYNXRomByte(uint16_t address) { return rom[address]; }
uint8_t LYNXReadRAM(uint16_t address) { return *_Bank1(address); }
void LYNXWriteRAM(uint16_t address,uint8_t data) { *_Bank1(address) = data; }

uint8_t LYNXReadPhysical(uint32_t address) {
    uint16_t a = address & 0xFFFF;
    switch (address >> 16) {
        case 0: return *_Bank1(a);
        case 1: return lynxBank2[a & 0x3FFF];
        case 2: return lynxBank3[a & 0x3FFF];
    }
    return (a < LYNX_ROM_SIZE) ? rom[a] : 0xFF;
}

void LYNXWritePhysical(uint32_t address,uint8_t data) {
    uint16_t a = address & 0xFFFF;
    switch (address >> 16) {
        case 0: *_Bank1(a) = data;break;
        case 1: lynxBank2[a & 0x3FFF] = data;break;
        case 2: lynxBank3[a & 0x3FFF] = data;break;
    }
}

bool LYNXIsRunningFast(void) { return LYNXGetSpeed() == 0 || starting; }
uint32_t LYNXGetFrameCount(void) { return frameCount; }
uint8_t LYNXGetBankLatch(void) { return bankLatch; }
uint8_t LYNXGetVideoLatch(void) { return lynxPort80; }
int LYNXFrameMicroseconds(void) { return frameT / (LYNX_CLOCK / 1000000); }

/**
 * @brief      Is the CPU held on BUSRQ at this time ?
 */
static bool _Held(uint64_t t) {
    uint8_t sel = lynxPort80 & (P80_ESEL | P80_DSEL);
    if (sel == 0) return false;
    if ((sel & P80_ESEL) && t >= eselFrom && t < eselUntil) return false;
    if ((sel & P80_DSEL) && t >= dselFrom && t < dselUntil) return false;
    return true;
}

/**
 * @brief      Run a line : the CPU, then the picture.
 *
 * @return     true at the end of the frame.
 */
static bool _RunLine(void) {
    static uint8_t blanked[128];
    CRTCLINE line;
    CRTCNextLine(&line);
    thirds += CRTCLineThirds();
    int lineT = thirds / 3;thirds %= 3;
    int columns = CRTCColumns();if (columns > 128) columns = 128;
    int displayT = line.displayed ? columns * 16 / 3 : 0;                            // The display enabled, from 0
    int cursorT = line.cursorColumn >= 0 ? line.cursorColumn * 16 / 3 : -1;
    int irqOff = -1;
    bool lineEnded = false;
    memset(blanked,0,columns);
    int t = lineCarry;
    if (line.displayed && (lynxPort80 & P80_VSEL)) {                                // Running on from the last line, with the RAM
        for (int c = 0;c < columns && c * 16 / 3 < lineCarry;c++) blanked[c] = 1;
    }
    while (t < lineT) {
        if (cursorT >= 0 && t >= cursorT) {                                         // CURSOR : INT, and DSEL's window
            Z80SetIRQ(true);irqOff = cursorT + 5;
            if (lynxPort80 & P80_DSEL) { dselFrom = now + cursorT + 5;dselUntil = dselFrom + DSEL_WINDOW; }
            cursorT = -1;
        }
        if (irqOff >= 0 && t >= irqOff) { Z80SetIRQ(breakKey);irqOff = -1; }
        if (!lineEnded && displayT > 0 && t >= displayT) {                          // The display ends : ESEL's window
            lineEnded = true;
            if (lynxPort80 & P80_ESEL) { eselFrom = now + displayT;eselUntil = eselFrom + ESEL_WINDOW; }
        }
        int next = lineT;                                                           // The next thing to happen
        if (cursorT > t && cursorT < next) next = cursorT;
        if (irqOff > t && irqOff < next) next = irqOff;
        if (!lineEnded && displayT > t && displayT < next) next = displayT;
        if (_Held(now + t)) {                                                       // Held : until something happens
            uint64_t open = (eselFrom > now + t) ? eselFrom : dselFrom;
            if (open > now + t && open < now + next) next = (int)(open - now);
            LYNXSoundRun(next - t,dac);
            t = next;
            continue;
        }
        bool inDisplay = t < displayT;
        bool vsel = (lynxPort80 & P80_VSEL) != 0;
        const uint64_t before = COMClockMicroseconds();
        int ran = Z80Execute(next - t);                                             // (stops when port $80 changes)
        lynxTimeCPU += COMClockMicroseconds() - before;
        if (ran <= 0) ran = 1;
        lynxTStates += ran;
        LYNXSoundRun(ran,dac);
        dac = dacNext;
        if (inDisplay && vsel) {                                                    // The CPU had the RAM : those cells blank
            int from = t * 3 / 16,to = (t + ran - 1) * 3 / 16;
            for (int c = from;c <= to && c < columns;c++) blanked[c] = 1;
        }
        t += ran;
    }
    if (irqOff >= 0) Z80SetIRQ(breakKey);
    lineCarry = t - lineT;
    now += lineT;
    const uint64_t before = COMClockMicroseconds();
    VIDDrawLine(&line,blanked);
    lynxTimeVideo += COMClockMicroseconds() - before;
    return line.frameEnd;
}

/**
 * @brief      Run a frame, then read the keyboard.
 *
 * @param[in]  draw  false : run it, but don't draw it
 */
void LYNXRunFrame(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    const uint64_t start = now,startUs = COMClockMicroseconds(),counted = lynxTimeCPU + lynxTimeVideo;
    frameCount++;
    VIDStartFrame(draw);
    for (int n = 0;n < 1024 && !_RunLine();n++) {}                                  // (a frame, however the 6845 is set)
    frameT = now - start;
    LYNXTrapsFrame();
    DSKUpdate();
    LYNXKeyboardUpdate();
    breakKey = KBDIsUSBKeyDown(KEY_PAUSE);Z80SetIRQ(breakKey);                     // BREAK is a switch on /INT
    LYNXJoystickUpdate();
    if (starting && (LYNXIsReady() || ++startFrames > 500)) starting = false;       // (A ROM that isn't BASIC never is.)
    lynxTimeOther += COMClockMicroseconds() - startUs - (lynxTimeCPU + lynxTimeVideo - counted);
}

/**
 * @brief      The debugger's lines about the machine.
 */
void LYNXDebugInfo(int line,char *buffer) {
    switch (line) {
        case 0: sprintf(buffer,"7F\t%02X\t80\t%02X",bankLatch,lynxPort80);break;
        case 1: sprintf(buffer,"DAC\t%02X\tRY\t%d",dac,LYNXIsReady());break;
        case 2: sprintf(buffer,"MD\t%s",model == LYNX_96K ? "96K" : "48K");break;
        default: buffer[0] = '\0';break;
    }
}
