// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_keyboard.c
//      Purpose :   The Lynx's keyboard matrix, from the PC's (or the board's USB) keyboard.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ten rows, read on port $80 with the row on A8-A11, active low (hardware.md 3.3). Keys
//      are matched by where they are : the Lynx's own shifted characters come with its SHIFT.
//

#include "lynx_local.h"
#include "usb_keycodes.h"

typedef struct { uint8_t usb,row,bit; } KEYMAP;

static const KEYMAP keys[] = {
    { KEY_LEFTSHIFT,0,7 },{ KEY_RIGHTSHIFT,0,7 },{ 0x29,0,6 },{ 0x51,0,5 },{ 0x52,0,4 },{ 0x1E,0,0 },
    { 0x06,1,5 },{ 0x07,1,4 },{ 0x1B,1,3 },{ 0x08,1,2 },{ 0x21,1,1 },{ 0x20,1,0 },
    { KEY_LEFTCTRL,2,6 },{ KEY_RIGHTCTRL,2,6 },{ 0x04,2,5 },{ 0x16,2,4 },{ 0x1D,2,3 },{ 0x1A,2,2 },{ 0x14,2,1 },{ 0x1F,2,0 },
    { 0x09,3,5 },{ 0x0A,3,4 },{ 0x19,3,3 },{ 0x17,3,2 },{ 0x15,3,1 },{ 0x22,3,0 },
    { 0x05,4,5 },{ 0x11,4,4 },{ 0x2C,4,3 },{ 0x0B,4,2 },{ 0x1C,4,1 },{ 0x23,4,0 },
    { 0x0D,5,5 },{ 0x10,5,3 },{ 0x18,5,2 },{ 0x25,5,1 },{ 0x24,5,0 },
    { 0x0E,6,5 },{ 0x36,6,3 },{ 0x12,6,2 },{ 0x0C,6,1 },{ 0x26,6,0 },
    { 0x33,7,5 },{ 0x37,7,3 },{ 0x0F,7,2 },{ 0x13,7,1 },{ 0x27,7,0 },
    { 0x34,8,5 },{ 0x38,8,3 },{ 0x2F,8,2 },{ 0x2E,8,1 },{ 0x2D,8,0 },                // ' is :, = is @
    { 0x4F,9,5 },{ 0x4D,9,4 },{ 0x28,9,3 },{ 0x50,9,2 },{ 0x30,9,1 },{ 0x2A,9,0 },{ 0x4C,9,0 },
};

static uint8_t matrix[16] = { [0 ... 15] = 0xFF };

static bool waitForUp = false;

void LYNXKeyboardWait(void) { waitForUp = true; }

/**
 * @brief      Read the keyboard into the matrix (once a frame).
 */
void LYNXKeyboardUpdate(void) {
    memset(matrix,0xFF,sizeof(matrix));
    if (waitForUp) {                                                                // The menu's keys are still down.
        waitForUp = false;
        for (int u = 4;u < 256;u++) waitForUp |= KBDIsUSBKeyDown(u);
    }
    for (unsigned i = 0;i < sizeof(keys) / sizeof(keys[0]) && !waitForUp;i++) {
        if (KBDIsUSBKeyDown(keys[i].usb)) matrix[keys[i].row] &= ~(1 << keys[i].bit);
    }
    if (lynxConfig.padKeys) LYNXJoystickKeys(matrix);
    int row,bit;bool shift;
    if (LYNXTypedKey(&row,&bit,&shift)) {                                           // Typing, to a program that reads the
        matrix[row] &= ~(1 << bit);                                                 // keys itself
        if (shift) matrix[0] &= ~0x80;
    }
}

uint8_t LYNXKeyboardRow(int row) {
    return matrix[row & 15];
}
