/* buttons.h - one bit per button, shared by the game, the ESP32 and the laptop. */
#ifndef BUTTONS_H
#define BUTTONS_H

enum {
    BTN_UP    = 1 << 0,
    BTN_DOWN  = 1 << 1,
    BTN_LEFT  = 1 << 2,
    BTN_RIGHT = 1 << 3,
    BTN_A     = 1 << 4,   /* flip gravity / confirm */
    BTN_B     = 1 << 5,   /* grab or drop / back */
    BTN_START = 1 << 6,   /* pause */
};

#endif /* BUTTONS_H */
