#include "motion.h"
#include "adxl345.h"
#include "pico/stdlib.h"
#include <math.h>

#define CALIBRATION_SAMPLES 200
#define ALPHA 0.3f
#define TILT_THRESHOLD 0.25f

static float offset_x = 0.0f;
static float offset_y = 0.0f;
static float offset_z = 0.0f;

static float filtered_x = 0.0f;
static float filtered_y = 0.0f;
static float filtered_z = 1.0f;

int motion_calibrate(void) {
    float sum_x = 0.0f;
    float sum_y = 0.0f;
    float sum_z = 0.0f;

    for (int i = 0; i < CALIBRATION_SAMPLES; i++) {
        float x, y, z;

        if (adxl345_read_xyz(&x, &y, &z) != 0)
            return -1;

        sum_x += x;
        sum_y += y;
        sum_z += z;

        sleep_ms(10);
    }

    offset_x = sum_x / CALIBRATION_SAMPLES;
    offset_y = sum_y / CALIBRATION_SAMPLES;
    offset_z = (sum_z / CALIBRATION_SAMPLES) - 1.0f;

    filtered_x = 0.0f;
    filtered_y = 0.0f;
    filtered_z = 1.0f;

    return 0;
}

int motion_read(float *x, float *y, float *z) {
    float raw_x, raw_y, raw_z;

    if (adxl345_read_xyz(&raw_x, &raw_y, &raw_z) != 0)
        return -1;

    raw_x -= offset_x;
    raw_y -= offset_y;
    raw_z -= offset_z;

    filtered_x += ALPHA * (raw_x - filtered_x);
    filtered_y += ALPHA * (raw_y - filtered_y);
    filtered_z += ALPHA * (raw_z - filtered_z);

    *x = filtered_x;
    *y = filtered_y;
    *z = filtered_z;

    return 0;
}

motion_direction_t motion_get_direction(float x, float y) {
    // Ignore small movements
    if (fabsf(x) < TILT_THRESHOLD &&
        fabsf(y) < TILT_THRESHOLD) {
        return MOTION_NEUTRAL;
    }

    // Select the dominant axis
    if (fabsf(x) >= fabsf(y)) {
        if (x > 0)
            return MOTION_RIGHT;
        else
            return MOTION_LEFT;
    } else {
        if (y > 0)
            return MOTION_UP;
        else
            return MOTION_DOWN;
    }
}