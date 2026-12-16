// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_crtc.c
//      Purpose :   The MC6845 CRTC, a line at a time.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Written from Motorola's MC6845 data sheet. Its character clock is 750KHz (the 6MHz dot clock / 8),
//      so a character is 16/3 of the Z80's T-states (4MHz). Only what the Lynx uses is done :
//      the vertical counters, the addresses, and the cursor (which makes the interrupt).
//

#include "lynx_local.h"

static uint8_t reg[18];
static int regSelect;
static int row,raster,adjust;                                                       // The vertical counters
static bool inAdjust;
static uint16_t rowAddress;                                                         // MA at the row's start
static int line;                                                                    // Lines since the frame began
static int frames;                                                                  // For the cursor's blinking

static const uint8_t mask[18] = { 0xFF,0xFF,0xFF,0xFF,0x7F,0x1F,0x7F,0x7F,0x03,0x1F,0x7F,0x1F,0x3F,0xFF,0x3F,0xFF,0x3F,0xFF };

/**
 * @brief      Reset : the registers are not cleared by the 6845's reset ; these are
 *             a 50Hz frame until BASIC sets its own.
 */
void CRTCReset(void) {
    static const uint8_t start[16] = { 47,32,38,0x33,77,2,63,68,0,3,0x20,0,0,0,0,0 };
    memcpy(reg,start,sizeof(start));
    regSelect = 0;row = raster = adjust = 0;inAdjust = false;rowAddress = 0;line = 0;
}

void CRTCWrite(int rs,uint8_t data) {
    if (rs == 0) { regSelect = data & 0x1F;return; }
    if (regSelect < 16) reg[regSelect] = data & mask[regSelect];
}

uint8_t CRTCRead(int rs) {
    if (rs == 0) return 0xFF;                                                       // (no status register : not driven)
    return (regSelect >= 14 && regSelect < 18) ? reg[regSelect] : 0x00;                      // Only the cursor and light pen read
}

int CRTCLineThirds(void) { return (reg[0] + 1) * 16; }
int CRTCColumns(void) { return reg[1]; }
int CRTCDisplayedLines(void) { return reg[6] * (reg[9] + 1); }

/**
 * @brief      The cursor, if it is on this line.
 */
static int _Cursor(void) {
    int mode = (reg[10] >> 5) & 3;
    if (mode == 1) return -1;                                                       // Off
    if (mode == 2 && (frames & 16)) return -1;                                      // Blinking, 1/16 and 1/32 of the field rate
    if (mode == 3 && (frames & 32)) return -1;
    int top = reg[10] & 0x1F,bottom = reg[11];
    if (raster < top || raster > bottom) return -1;
    int cursor = (reg[14] << 8) | reg[15];
    int column = cursor - rowAddress;
    return (column >= 0 && column < reg[1]) ? column : -1;
}

/**
 * @brief      The line about to be scanned, then on to the next.
 */
void CRTCNextLine(CRTCLINE *out) {
    out->displayed = !inAdjust && row < reg[6] && reg[1] > 0;
    out->line = line;
    out->address = (rowAddress * 4 + raster * 32) & 0x1FFF;
    out->cursorColumn = out->displayed ? _Cursor() : -1;                            // (CURSOR only with the display enabled)
    out->frameEnd = false;
    line++;
    if (inAdjust) {                                                                 // The extra lines, R5
        if (++adjust < reg[5]) return;
    } else {
        if (raster != reg[9]) { raster++;return; }
        raster = 0;
        rowAddress = (rowAddress + reg[1]) & 0x3FFF;
        if (row != reg[4]) { row++;return; }
        if (reg[5] != 0) { inAdjust = true;adjust = 0;return; }
    }
    out->frameEnd = true;                                                           // A new frame
    inAdjust = false;row = raster = 0;line = 0;frames++;
    rowAddress = ((reg[12] << 8) | reg[13]) & 0x3FFF;
}
