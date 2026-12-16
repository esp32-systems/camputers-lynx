// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_screen.c
//      Purpose :   The screen as text, read from the picture.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The Lynx draws its characters, 6 x 10 pixels, and keeps no text. Each place is matched with
//      the font BASIC is using (the address at $626F, 10 bytes a character, the low 6 bits), either
//      way round. BASIC can print anywhere, so the grid is put where most characters match.
//

#include "lynx_local.h"

#define FONT_POINTER    (0x626F)
#define SCREEN_LINES    (252)                                                       // Displayed, and 256 pixels across

static uint64_t font[96];                                                           // $20-$7F, 60 bits each

//
//      A pixel's colour.
//
static int _Pixel(int x,int y) {
    int a = y * 32 + (x >> 3),bit = 7 - (x & 7);
    return ((lynxBank2[a] >> bit) & 1) | (((lynxBank2[a + 0x2000] >> bit) & 1) << 1) |
           (((lynxBank3[a + ((lynxPort80 & P80_KSEL) ? 0 : 0x2000)] >> bit) & 1) << 2);
}

static uint8_t _Match(int x,int y) {
    if (x + 6 > 256 || y + 10 > SCREEN_LINES) return ' ';
    uint64_t cell = 0;
    int first = _Pixel(x,y);
    for (int row = 0;row < 10;row++) {
        for (int col = 0;col < 6;col++) cell = (cell << 1) | (_Pixel(x + col,y + row) != first);
    }
    if (cell == 0) return ' ';
    uint64_t other = ~cell & 0xFFFFFFFFFFFFFFFULL;
    for (int c = 1;c < 96;c++) {
        if (font[c] != 0 && (font[c] == cell || font[c] == other)) return c + ' ';
    }
    return 0;                                                                       // Not a character
}

/**
 * @brief      Read the screen.
 *
 * @param[out] chars    LYNX_SCREEN_COLUMNS x LYNX_SCREEN_ROWS, ASCII (0 : not a character)
 *
 * @return     false if there are no characters at all.
 */
bool LYNXGetTextScreen(uint8_t *chars,int *columns,int *rows) {
    uint16_t base = LYNXReadRAM(FONT_POINTER) | (LYNXReadRAM(FONT_POINTER + 1) << 8);
    for (int c = 0;c < 96;c++) {
        font[c] = 0;
        for (int i = 0;i < 10;i++) {
            uint16_t a = base + (c + ' ') * 10 + i;
            font[c] = (font[c] << 6) | ((a < LYNX_ROM_SIZE ? LYNXRomByte(a) : LYNXReadRAM(a)) & 0x3F);
        }
    }
    int best = 0,bestX = 0,bestY = 0;
    for (int y = 0;y < 10;y++) {
        for (int x = 0;x < 6;x++) {
            int n = 0;
            for (int i = 0;i < LYNX_SCREEN_COLUMNS * LYNX_SCREEN_ROWS;i++) {
                uint8_t c = _Match(x + (i % LYNX_SCREEN_COLUMNS) * 6,y + (i / LYNX_SCREEN_COLUMNS) * 10);
                if (c > ' ') n++;
            }
            if (n > best) { best = n;bestX = x;bestY = y; }
        }
    }
    *columns = LYNX_SCREEN_COLUMNS;*rows = LYNX_SCREEN_ROWS;
    for (int i = 0;i < LYNX_SCREEN_COLUMNS * LYNX_SCREEN_ROWS;i++) {
        chars[i] = _Match(bestX + (i % LYNX_SCREEN_COLUMNS) * 6,bestY + (i / LYNX_SCREEN_COLUMNS) * 10);
    }
    return best > 0;
}
