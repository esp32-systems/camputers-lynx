// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_joystick.c
//      Purpose :   The Joystick Interface pack, from the gamepads and the keypad.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ports $7A (the left joystick, JOYSTK(0)) and $7B (the right) : bit 0 up, 1 down, 2 left,
//      3 right, 5 fire, 0 when pressed (hardware.md 3.5). Gamepads 1 and 2 are the joysticks ;
//      the numeric keypad is the left one too (8 2 4 6, 0 or Enter to fire).
//

#include "lynx_local.h"
#include "usb_keycodes.h"

enum { UP = 0x01,DOWN = 0x02,LEFT = 0x04,RIGHT = 0x08,FIRE = 0x20 };

static uint8_t first = 0;                                                           // The first gamepad and the keypad
static uint8_t pads[2];                                                             // 1 is pressed

static uint8_t heldButtons[2];                                                      // control.py's
static int heldFrames[2];                                                           // For how long, 0 until changed

void LYNXHoldJoystick(int player,uint8_t buttons,int frames) {
    heldButtons[player & 1] = (buttons & 0x0F) | ((buttons & 0x10) ? FIRE : 0);heldFrames[player & 1] = frames;
}

void LYNXJoystickUpdate(void) {
    uint8_t player[2] = { 0,0 };
    bool isSecond = false;
    for (int i = 0;i < 2;i++) {
        HIDGAMEPAD *g = HIDReadGamepad(i);
        if (g == NULL || !g->connected) continue;                                   // (Not the keyboard's letters)
        isSecond = (i == 1);
        if (g->dy < 0) player[i] |= UP;
        if (g->dy > 0) player[i] |= DOWN;
        if (g->dx < 0) player[i] |= LEFT;
        if (g->dx > 0) player[i] |= RIGHT;
        if (g->a || g->b || g->x || g->y) player[i] |= FIRE;
    }
    if (KBDIsUSBKeyDown(KEY_KP8)) player[0] |= UP;
    if (KBDIsUSBKeyDown(KEY_KP2)) player[0] |= DOWN;
    if (KBDIsUSBKeyDown(KEY_KP4)) player[0] |= LEFT;
    if (KBDIsUSBKeyDown(KEY_KP6)) player[0] |= RIGHT;
    if (KBDIsUSBKeyDown(KEY_KP0) || KBDIsUSBKeyDown(KEY_KPENTER)) player[0] |= FIRE;
    first = player[0] | heldButtons[0];
    for (int i = 0;i < 2;i++) {                                                     // The first has both, if that was chosen and there is no second
        const bool isFirst = (lynxConfig.firstStick == 2) ? (i == 0 || !isSecond) : (i == lynxConfig.firstStick);
        pads[i] = heldButtons[i] | player[isFirst ? 0 : 1];
        if (heldFrames[i] > 0 && --heldFrames[i] == 0) heldButtons[i] = 0;
    }
}

uint8_t LYNXJoystickRead(int which) {
    return lynxConfig.joystick ? ~pads[which & 1] : 0xFF;
}

/**
 * @brief      Gamepad 1 (or the keypad) as the cursor keys and space.
 */
void LYNXJoystickKeys(uint8_t *matrix) {
    if (first & UP) matrix[0] &= ~0x10;
    if (first & DOWN) matrix[0] &= ~0x20;
    if (first & LEFT) matrix[9] &= ~0x04;
    if (first & RIGHT) matrix[9] &= ~0x20;
    if (first & FIRE) matrix[4] &= ~0x08;
}
