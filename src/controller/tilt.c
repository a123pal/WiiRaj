#include "tilt.h"

#include <math.h>

#define DEG_TO_RAD(d) ((d) * (float)M_PI / 180.0f)

// fraction of each new sample mixed into the filter, lower is smoother but more lag
#define FILTER_ALPHA 0.25f

// tilt past MAX_TILT reads as full input
// tilt within DEAD_ZONE reads as 0
#define MAX_TILT_RAD  DEG_TO_RAD(45.0f)
#define DEAD_ZONE_RAD DEG_TO_RAD(5.0f)

// angles from the direction of gravity, not valid while the controller is accelerating
static float roll_of(const adxl345_accel_t* a) {
    return atan2f(a->y, a->z);
}

static float pitch_of(const adxl345_accel_t* a) {
    return atan2f(-a->x, sqrtf(a->y * a->y + a->z * a->z));
}

// rescale past the dead zone so output starts at 0
static float to_input(float angle) {
    const float range = MAX_TILT_RAD - DEAD_ZONE_RAD;

    if (angle > MAX_TILT_RAD)
        return 1.0f;
    if (angle < -MAX_TILT_RAD)
        return -1.0f;
    if (angle > DEAD_ZONE_RAD)
        return (angle - DEAD_ZONE_RAD) / range;
    if (angle < -DEAD_ZONE_RAD)
        return (angle + DEAD_ZONE_RAD) / range;
    return 0.0f;
}

void tilt_init(tilt_state_t* tilt_state, const adxl345_accel_t* first_accel) {
    tilt_state->filtered_accel = *first_accel;
    tilt_state->neutral_roll = 0.0f;
    tilt_state->neutral_pitch = 0.0f;
}

tilt_input_t tilt_update(tilt_state_t* tilt_state, const adxl345_accel_t* raw_accel) {
    tilt_state->filtered_accel.x += FILTER_ALPHA * (raw_accel->x - tilt_state->filtered_accel.x);
    tilt_state->filtered_accel.y += FILTER_ALPHA * (raw_accel->y - tilt_state->filtered_accel.y);
    tilt_state->filtered_accel.z += FILTER_ALPHA * (raw_accel->z - tilt_state->filtered_accel.z);

    tilt_input_t tilt;
    tilt.x = to_input(roll_of(&tilt_state->filtered_accel) - tilt_state->neutral_roll);
    tilt.y = to_input(pitch_of(&tilt_state->filtered_accel) - tilt_state->neutral_pitch);
    return tilt;
}

void tilt_set_neutral(tilt_state_t* tilt_state) {
    tilt_state->neutral_roll = roll_of(&tilt_state->filtered_accel);
    tilt_state->neutral_pitch = pitch_of(&tilt_state->filtered_accel);
}
