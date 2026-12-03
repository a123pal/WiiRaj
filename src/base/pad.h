#ifndef PAD_H
#define PAD_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"

// turns the raw inputs into one simple gamepad for the menu and games (no hardware access)
//
// controller linked: tilt = stick, controller A or the up button = A,
//                    controller Home or the down button = Home
// buttons only:      hold up/down = move the stick, tap = previous/next in menus,
//                    press both = A, hold both = Home

// bits in the controller's button byte
#define CONTROLLER_BUTTON_A    0x01
#define CONTROLLER_BUTTON_HOME 0x02

typedef struct {
    bool up_button, down_button; // the proton's own buttons on the base
    bool controller_connected;
    float tilt_x, tilt_y;       // -1..1 from the controller
    uint8_t controller_buttons; // CONTROLLER_BUTTON_ bits currently held
} raw_input_t;

typedef struct {
    float stick_x, stick_y;        // -1..1
    bool has_stick_y;              // only the controller has a second axis
    bool a_pressed, home_pressed;  // pressed this tick
    bool menu_previous, menu_next; // move through a menu this tick
    bool controller_connected;
} pad_t;

// what pad_update() remembers from one tick to the next
typedef struct {
    bool was_connected;
    float stick_x; // kept across a mode switch so the paddle doesn't jump

    // controller mode
    bool a_was_held, home_was_held;
    int menu_tilt_side; // -1, 0 or +1: which way the controller leans, for menu steps

    // buttons-only mode
    bool up_was_tapping, down_was_tapping; // held on its own, so releasing it is a tap
    bool both_held;
    int both_held_ticks;
    bool home_sent;              // this two-button hold already counted as Home
    bool wait_for_both_released; // after a two-button press, ignore buttons until both are up
} pad_state_t;

void pad_init(pad_state_t* state);
// one 60 Hz tick
void pad_update(pad_state_t* state, const raw_input_t* raw, const config_t* config, pad_t* pad);

#endif
