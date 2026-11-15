#ifndef MOTION_H
#define MOTION_H

typedef enum {
    MOTION_NEUTRAL = 0,
    MOTION_LEFT,
    MOTION_RIGHT,
    MOTION_UP,
    MOTION_DOWN
} motion_direction_t;

int motion_calibrate(void);
int motion_read(float *x, float *y, float *z);

motion_direction_t motion_get_direction(float x, float y);

#endif