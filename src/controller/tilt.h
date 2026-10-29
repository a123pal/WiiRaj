#ifndef TILT_H
#define TILT_H

#include "adxl345.h"

// state kept between samples
typedef struct {
    adxl345_accel_t filtered_accel; // low pass state in g
    float neutral_roll;             // radians
    float neutral_pitch;
} tilt_state_t;

// controller inputs, normalized -1, 1 with dead zone
typedef struct {
    float x; // roll: left/right
    float y; // pitch: forward/back
} tilt_input_t;

// seeds the filter with the first sample
void tilt_init(tilt_state_t* tilt_state, const adxl345_accel_t* first_accel);

// filters one raw sample
tilt_input_t tilt_update(tilt_state_t* tilt_state, const adxl345_accel_t* raw_accel);

// treats the current filtered orientation as level
void tilt_set_neutral(tilt_state_t* tilt_state);

#endif
