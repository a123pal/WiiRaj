#ifndef ADXL345_H
#define ADXL345_H

#include <stdint.h>

void adxl345_init(void);
int adxl345_read_register(uint8_t reg, uint8_t *value);

#endif