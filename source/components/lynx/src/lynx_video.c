// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_video.c
//      Purpose :   The Lynx's picture : three planes, a line at a time.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each byte is 8 pixels, bit 7 on the left. Blue is bank 2's first 8K, red its second,
//      green bank 3's second (or its first, the alternate green, with KSEL). A colour is
//      blue x 1 + red x 2 + green x 4 (hardware.md 4). Lynx pixels are drawn 4 wide, and the
//      248 lines fill the display's 720, so most are 3 high and some 2 (about the shape on a
//      TV). Only lines that have changed are drawn.
//

#include "lynx_local.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define SCALE_X         (4)
#define MAX_COLUMNS     (DSP_WIDTH / (8 * SCALE_X))
#define MAX_LINES       (DSP_HEIGHT / 2)
#define GREY            (8)                                                         // The palette's entry for
#define BLANKED_RGB     (0x808080)                                                  // cells the CPU had (hardware.md 4.2)

typedef struct { uint8_t b[MAX_COLUMNS],r[MAX_COLUMNS],g[MAX_COLUMNS],grey[MAX_COLUMNS]; } LINEDATA;

static LINEDATA shown[MAX_LINES];                                                   // What is on the display
static bool isShown[MAX_LINES];                                                     // and whether it is
static bool drawing,redraw = true;
static int columns,lines,left;

static const uint32_t palette[9] = {
    0x000000,0x0000FF,0xFF0000,0xFF00FF,0x00FF00,0x00FFFF,0xFFFF00,0xFFFFFF,BLANKED_RGB
};
static uint32_t pixels[9][3];                                                       // Each colour, 4 pixels (12 bytes)

/**
 * @brief      Draw it all again (something else has drawn on the display).
 */
void LYNXRedraw(void) { redraw = true; }

static inline int _Row(int line) {                                                  // The display's row for a line
    return (lines * 3 <= DSP_HEIGHT) ? (DSP_HEIGHT - lines * 3) / 2 + line * 3 : line * DSP_HEIGHT / lines;
}

/**
 * @brief      A frame starts : where it goes (the display is cleared if that has moved).
 */
void VIDStartFrame(bool draw) {
    drawing = draw;
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;
    bool showing = DBGIsShowing();                                                  // Not over the debugger
    if (showing) drawing = false;
    if (wasShowing && !showing) redraw = true;
    wasShowing = showing;
    #endif
    if (!drawing) return;
    int c = CRTCColumns(),l = CRTCDisplayedLines();
    if (c > MAX_COLUMNS) c = MAX_COLUMNS;
    if (l > MAX_LINES) l = MAX_LINES;
    if (c == columns && l == lines && !redraw) return;
    columns = c;lines = l;redraw = false;
    left = (DSP_WIDTH - columns * 8 * SCALE_X) / 2;
    for (int i = 0;i < 9;i++) {
        uint8_t *p = (uint8_t *)pixels[i];
        for (int x = 0;x < 4;x++) { *p++ = palette[i];*p++ = palette[i] >> 8;*p++ = palette[i] >> 16; }
    }
    memset(isShown,0,sizeof(isShown));
    DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0x000000);
    DSPFlush(0,DSP_HEIGHT);
}

/**
 * @brief      Draw a line of the picture, if it has changed.
 *
 * @param[in]  line     The 6845's line
 * @param[in]  blanked  For each column, whether the CPU had the video RAM as it was scanned
 */
void VIDDrawLine(const CRTCLINE *line,const uint8_t *blanked) {
    if (!drawing || !line->displayed || line->line >= lines) return;
    static LINEDATA d;
    const uint8_t *green = lynxBank3 + ((lynxPort80 & P80_KSEL) ? 0x0000 : 0x2000);
    for (int c = 0;c < columns;c++) {
        uint16_t a = (line->address + c) & 0x1FFF;
        if (blanked[c]) {                                                           // Black on the Lynx ; grey, to be seen
            d.b[c] = d.r[c] = d.g[c] = 0;d.grey[c] = lynxConfig.showBlanking;
        } else {
            d.b[c] = lynxBank2[a];d.r[c] = lynxBank2[a + 0x2000];d.g[c] = green[a];d.grey[c] = 0;
        }
    }
    if (isShown[line->line] && memcmp(&d,&shown[line->line],sizeof(d)) == 0) return;
    isShown[line->line] = true;
    shown[line->line] = d;
    int y = _Row(line->line);
    uint8_t *row = DSPRowBuffer();
    uint32_t *p = (uint32_t *)(row + left * DSP_BYTES_PER_PIXEL);
    for (int c = 0;c < columns;c++) {
        int b = d.b[c],r = d.r[c] << 1,g = d.g[c] << 2;
        for (int bit = 7;bit >= 0;bit--) {
            const uint32_t *s = pixels[d.grey[c] ? GREY : (((b >> bit) & 1) | ((r >> bit) & 2) | ((g >> bit) & 4))];
            *p++ = s[0];*p++ = s[1];*p++ = s[2];
        }
    }
    DSPRowOutput(row,left * DSP_BYTES_PER_PIXEL,columns * 8 * SCALE_X * DSP_BYTES_PER_PIXEL,y,_Row(line->line + 1) - y);
}
