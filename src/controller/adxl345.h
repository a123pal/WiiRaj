#ifndef ADXL345_H
#define ADXL345_H

#include <stdbool.h>

#include "hardware/i2c.h"

typedef struct {
    float x;
    float y;
    float z;
} adxl345_accel_t;

// I2C bus and pins must already be initialized
// returns false on failure
bool adxl345_init(i2c_inst_t* i2c);

// reads all three axes from one sample in g
bool adxl345_read(adxl345_accel_t* accel);

#endif
