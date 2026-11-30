#include "pad.h"

#define STICK_RATE      0.045f // button-driven stick speed per tick: edge to edge in ~0.75 s
#define HOME_HOLD_TICKS 42     // hold both buttons this long (0.7 s) for Home
#define TILT_ENTER      0.5f   // tilt past this to move in a menu...
#define TILT_LEAVE      0.25f  // ...and come back inside this before the next move

static float clamp1(float v) {
    return v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
}

void pad_init(pad_state_t* s) {
    *s = (pad_state_t){0};
}

static void update_controller(pad_state_t* s, const pad_raw_t* raw, const config_t* cfg, pad_t* out) {
    float gain = cfg->tilt_gain / 100.0f;
    out->x = clamp1(raw->tilt_x * gain * (cfg->tilt_invert_x ? -1.0f : 1.0f));
    out->y = clamp1(raw->tilt_y * gain * (cfg->tilt_invert_y ? -1.0f : 1.0f));
    out->has_y = true;

    bool a = (raw->held & PAD_BTN_A) || raw->btn_upper;
    bool home = (raw->held & PAD_BTN_HOME) || raw->btn_lower;
    out->a = a && !s->was_a;
    out->home = home && !s->was_home;
    s->was_a = a;
    s->was_home = home;

    // one menu step per lean
    int zone = s->tilt_zone;
    if (out->x > TILT_ENTER) {
        zone = 1;
    }
    else if (out->x < -TILT_ENTER) {
        zone = -1;
    }
    else if (out->x > -TILT_LEAVE && out->x < TILT_LEAVE) {
        zone = 0;
    }
    out->next = zone == 1 && s->tilt_zone != 1;
    out->prev = zone == -1 && s->tilt_zone != -1;
    s->tilt_zone = zone;
}

static void update_buttons(pad_state_t* s, const pad_raw_t* raw, pad_t* out) {
    bool upper = raw->btn_upper, lower = raw->btn_lower;

    if (s->wait_release) { // after a two-button press, ignore everything until both are up
        if (!upper && !lower) {
            s->wait_release = false;
        }
    }
    else if (upper && lower) {
        if (!s->chord) {
            s->chord = true;
            s->chord_ticks = 0;
            s->home_fired = false;
        }
        if (++s->chord_ticks == HOME_HOLD_TICKS) {
            out->home = true;
            s->home_fired = true;
        }
    }
    else if (s->chord) { // two-button press just ended
        out->a = !s->home_fired;
        s->chord = false;
        s->wait_release = upper || lower;
    }
    else {
        if (upper) {
            s->stick_x -= STICK_RATE;
        }
        if (lower) {
            s->stick_x += STICK_RATE;
        }
        s->stick_x = clamp1(s->stick_x);
        // a button released on its own is a menu step
        out->prev = !upper && s->was_upper;
        out->next = !lower && s->was_lower;
    }
    // while a two-button press is being handled, single releases must not count as taps
    s->was_upper = upper && !s->chord && !s->wait_release;
    s->was_lower = lower && !s->chord && !s->wait_release;
    out->x = s->stick_x;
    out->y = 0.0f;
    out->has_y = false;
}

void pad_update(pad_state_t* s, const pad_raw_t* raw, const config_t* cfg, pad_t* out) {
    *out = (pad_t){0};
    out->controller = raw->connected;

    if (raw->connected != s->was_connected) { // switching modes: forget half-finished presses
        float keep = s->stick_x;
        pad_init(s);
        s->stick_x = keep;
        s->was_connected = raw->connected;
        // buttons already held at the switch must not fire
        s->was_a = (raw->held & PAD_BTN_A) || raw->btn_upper;
        s->was_home = (raw->held & PAD_BTN_HOME) || raw->btn_lower;
        s->wait_release = !raw->connected && (raw->btn_upper || raw->btn_lower);
    }
    if (raw->connected) {
        update_controller(s, raw, cfg, out);
        s->stick_x = out->x; // so the paddle doesn't jump if the link drops
    }
    else {
        update_buttons(s, raw, out);
    }
}
