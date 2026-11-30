#ifndef PAD_H
#define PAD_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"

// turns raw inputs into what the menu and games use (no hardware access)
//
// controller linked: tilt = stick, controller A or upper button = A,
//                    controller Home or lower button = Home
// two buttons only:  hold upper/lower = move the stick, tap = previous/next in menus,
//                    press both = A, hold both = Home

#define PAD_BTN_A    0x01 // bits in the controller's button byte
#define PAD_BTN_HOME 0x02

typedef struct {
    bool btn_upper, btn_lower; // proton GP21 / GP26
    bool connected;            // controller link is up
    float tilt_x, tilt_y;      // -1..1 from the controller
    uint8_t held;              // controller button bits
} pad_raw_t;

typedef struct {
    float x, y;       // stick, -1..1
    bool has_y;       // true with a controller
    bool a, home;     // pressed this tick
    bool prev, next;  // menu movement this tick
    bool controller;  // controller link is up
} pad_t;

typedef struct {
    float stick_x;
    bool was_upper, was_lower, was_a, was_home;
    bool chord, home_fired, wait_release;
    int chord_ticks;
    int tilt_zone; // -1, 0, +1: which side the tilt is leaning for menu movement
    bool was_connected;
} pad_state_t;

void pad_init(pad_state_t* s);
void pad_update(pad_state_t* s, const pad_raw_t* raw, const config_t* cfg, pad_t* out);

#endif
