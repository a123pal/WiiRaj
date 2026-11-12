#include "adxl345.h"
#include "pico/stdlib.h"
#include "hardware/i2c.h"

#define I2C_PORT i2c0
#define I2C_SDA 4
#define I2C_SCL 5
#define I2C_BAUD 100000

#define ADXL345_ADDR 0x53

#define REG_BW_RATE     0x2C
#define REG_POWER_CTL   0x2D
#define REG_DATA_FORMAT 0x31
#define REG_DATAX0      0x32

#define G_PER_LSB 0.00390625f

void adxl345_init(void) {
    i2c_init(I2C_PORT, I2C_BAUD);

    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);

    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);
}

int adxl345_read_register(uint8_t reg, uint8_t *value) {
    int result = i2c_write_blocking(
        I2C_PORT, ADXL345_ADDR, &reg, 1, true
    );

    if (result != 1) {
        return -1;
    }

    result = i2c_read_blocking(
        I2C_PORT, ADXL345_ADDR, value, 1, false
    );

    return (result == 1) ? 0 : -1;
}

int adxl345_write_register(uint8_t reg, uint8_t value) {
    uint8_t data[2] = {reg, value};

    int result = i2c_write_blocking(
        I2C_PORT, ADXL345_ADDR, data, 2, false
    );

    return (result == 2) ? 0 : -1;
}

int adxl345_configure(void) {
    // Enter standby mode
    if (adxl345_write_register(REG_POWER_CTL, 0x00) != 0)
        return -1;

    // Set output data rate to 200 Hz
    if (adxl345_write_register(REG_BW_RATE, 0x0B) != 0)
        return -1;

    // Full resolution, +/-16g range
    if (adxl345_write_register(REG_DATA_FORMAT, 0x0B) != 0)
        return -1;

    // Enable measurement mode
    if (adxl345_write_register(REG_POWER_CTL, 0x08) != 0)
        return -1;

    sleep_ms(100);

    return 0;
}

int adxl345_read_xyz(float *x, float *y, float *z) {
    uint8_t reg = REG_DATAX0;
    uint8_t data[6];

    // Select the first acceleration register
    int result = i2c_write_blocking(
        I2C_PORT, ADXL345_ADDR, &reg, 1, true
    );

    if (result != 1) {
        return -1;
    }

    // Read all six acceleration bytes
    result = i2c_read_blocking(
        I2C_PORT, ADXL345_ADDR, data, 6, false
    );

    if (result != 6) {
        return -1;
    }

    int16_t raw_x = (int16_t)(
        (uint16_t)data[0] | ((uint16_t)data[1] << 8)
    );

    int16_t raw_y = (int16_t)(
        (uint16_t)data[2] | ((uint16_t)data[3] << 8)
    );

    int16_t raw_z = (int16_t)(
        (uint16_t)data[4] | ((uint16_t)data[5] << 8)
    );

    // Convert raw readings into g units
    *x = raw_x * G_PER_LSB;
    *y = raw_y * G_PER_LSB;
    *z = raw_z * G_PER_LSB;

    return 0;
}