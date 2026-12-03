#include "pad.h"

#define BUTTON_STICK_SPEED                                                                         \
    0.045f // stick movement per tick while a button is held: edge to edge in ~0.75 s
#define HOME_HOLD_TICKS 42    // hold both buttons this long (0.7 s) for Home
#define MENU_TILT_ENTER 0.5f  // lean past this to move one step in a menu...
#define MENU_TILT_LEAVE 0.25f // ...and come back inside this before the next step

static float clamp_to_one(float value) {
    if (value < -1.0f) {
        return -1.0f;
    }
    if (value > 1.0f) {
        return 1.0f;
    }
    return value;
}

void pad_init(pad_state_t* state) {
    *state = (pad_state_t){0};
}

// controller mode

static void apply_tilt(const raw_input_t* raw, const config_t* config, pad_t* pad) {
    float gain = config->tilt_gain / 100.0f;
    float direction_x = config->tilt_invert_x ? -1.0f : 1.0f;
    float direction_y = config->tilt_invert_y ? -1.0f : 1.0f;
    pad->stick_x = clamp_to_one(raw->tilt_x * gain * direction_x);
    pad->stick_y = clamp_to_one(raw->tilt_y * gain * direction_y);
    pad->has_stick_y = true;
}

static bool a_held(const raw_input_t* raw) {
    return (raw->controller_buttons & CONTROLLER_BUTTON_A) || raw->up_button;
}

static bool home_held(const raw_input_t* raw) {
    return (raw->controller_buttons & CONTROLLER_BUTTON_HOME) || raw->down_button;
}

static void detect_button_presses(pad_state_t* state, const raw_input_t* raw, pad_t* pad) {
    bool a = a_held(raw);
    bool home = home_held(raw);
    pad->a_pressed = a && !state->a_was_held;
    pad->home_pressed = home && !state->home_was_held;
    state->a_was_held = a;
    state->home_was_held = home;
}

// one menu step each time the controller leans far enough to one side
static void step_menu_with_tilt(pad_state_t* state, pad_t* pad) {
    int side = state->menu_tilt_side;
    if (pad->stick_x > MENU_TILT_ENTER) {
        side = 1;
    }
    else if (pad->stick_x < -MENU_TILT_ENTER) {
        side = -1;
    }
    else if (pad->stick_x > -MENU_TILT_LEAVE && pad->stick_x < MENU_TILT_LEAVE) {
        side = 0;
    }
    // in between keeps the old side, so a shaky hand doesn't step twice

    pad->menu_next = side == 1 && state->menu_tilt_side != 1;
    pad->menu_previous = side == -1 && state->menu_tilt_side != -1;
    state->menu_tilt_side = side;
}

static void update_from_controller(pad_state_t* state, const raw_input_t* raw,
                                   const config_t* config, pad_t* pad) {
    apply_tilt(raw, config, pad);
    detect_button_presses(state, raw, pad);
    step_menu_with_tilt(state, pad);
    state->stick_x = pad->stick_x;
}

// buttons-only mode

static void hold_both_buttons(pad_state_t* state, pad_t* pad) {
    if (!state->both_held) { // just started
        state->both_held = true;
        state->both_held_ticks = 0;
        state->home_sent = false;
    }
    state->both_held_ticks++;
    if (state->both_held_ticks == HOME_HOLD_TICKS) {
        pad->home_pressed = true;
        state->home_sent = true;
    }
}

// a short two-button press is A. a long one already sent Home while it was held
static void release_both_buttons(pad_state_t* state, pad_t* pad, bool one_still_held) {
    pad->a_pressed = !state->home_sent;
    state->both_held = false;
    state->wait_for_both_released = one_still_held;
}

static void slide_stick(pad_state_t* state, bool up, bool down) {
    if (up) {
        state->stick_x -= BUTTON_STICK_SPEED;
    }
    if (down) {
        state->stick_x += BUTTON_STICK_SPEED;
    }
    state->stick_x = clamp_to_one(state->stick_x);
}

static void update_from_buttons(pad_state_t* state, const raw_input_t* raw, pad_t* pad) {
    bool up = raw->up_button;
    bool down = raw->down_button;

    if (state->wait_for_both_released) {
        if (!up && !down) {
            state->wait_for_both_released = false;
        }
    }
    else if (up && down) {
        hold_both_buttons(state, pad);
    }
    else if (state->both_held) {
        release_both_buttons(state, pad, up || down);
    }
    else {
        slide_stick(state, up, down);
        // a button released on its own is a menu step
        pad->menu_previous = !up && state->up_was_tapping;
        pad->menu_next = !down && state->down_was_tapping;
    }

    // a release only counts as a tap when no two-button press is going on
    bool single_button_mode = !state->both_held && !state->wait_for_both_released;
    state->up_was_tapping = up && single_button_mode;
    state->down_was_tapping = down && single_button_mode;

    pad->stick_x = state->stick_x;
    pad->stick_y = 0.0f;
    pad->has_stick_y = false;
}

// the controller just connected or disconnected: forget half-finished presses,
// and don't let buttons that are already held fire
static void switch_mode(pad_state_t* state, const raw_input_t* raw) {
    float stick_x = state->stick_x;
    pad_init(state);
    state->stick_x = stick_x;
    state->was_connected = raw->controller_connected;
    state->a_was_held = a_held(raw);
    state->home_was_held = home_held(raw);
    bool base_button_held = raw->up_button || raw->down_button;
    state->wait_for_both_released = !raw->controller_connected && base_button_held;
}

void pad_update(pad_state_t* state, const raw_input_t* raw, const config_t* config, pad_t* pad) {
    *pad = (pad_t){0};
    pad->controller_connected = raw->controller_connected;

    if (raw->controller_connected != state->was_connected) {
        switch_mode(state, raw);
    }
    if (raw->controller_connected) {
        update_from_controller(state, raw, config, pad);
    }
    else {
        update_from_buttons(state, raw, pad);
    }
}
