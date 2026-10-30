#include "adxl345.h"
#include "pico/stdlib.h"
#include "hardware/i2c.h"

#define I2C_PORT i2c0
#define I2C_SDA 4
#define I2C_SCL 5
#define I2C_BAUD 100000

#define ADXL345_ADDR 0x53

void adxl345_init(void) {
    // Initialize I2C0 at 100 kHz
    i2c_init(I2C_PORT, I2C_BAUD);

    // Configure GP4 and GP5 for I2C
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);

    // Enable internal pull-ups
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);
}

int adxl345_read_register(uint8_t reg, uint8_t *value) {
    // Tell the ADXL345 which register to read
    int result = i2c_write_blocking(I2C_PORT, ADXL345_ADDR, &reg, 1, true);

    if (result != 1) {
        return -1;
    }

    // Read one byte from the register
    result = i2c_read_blocking(I2C_PORT, ADXL345_ADDR, value, 1, false);

    if (result != 1) {
        return -1;
    }

    return 0;
}