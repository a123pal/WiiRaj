#include "adxl345.h"

#include <stdint.h>

// 0x53 with SDO/ALT ADDRESS tied low, 0x1D with it tied high
#define ADXL345_ADDR 0x53

#define I2C_TIMEOUT_US 5000

// Registers
#define REG_DEVID       0x00
#define REG_BW_RATE     0x2C
#define REG_POWER_CTL   0x2D
#define REG_DATA_FORMAT 0x31
#define REG_DATAX0      0x32

#define DEVID 0xE5

#define BW_RATE_200HZ         0x0B
#define POWER_CTL_MEASURE     (1 << 3)
#define DATA_FORMAT_FULL_RES  (1 << 3)
#define DATA_FORMAT_RANGE_16G 0x03

// Full-resolution sensitivity: ~3.9 mg/LSB at every range
#define G_PER_LSB 0.00390625f

static i2c_inst_t *adxl_i2c;

static bool write_reg(uint8_t reg, uint8_t value) {
    uint8_t buf[2] = {reg, value};
    return i2c_write_timeout_us(adxl_i2c, ADXL345_ADDR, buf, 2, false,
                                I2C_TIMEOUT_US) == 2;
}

// multi byte reads increment the address automatically
static bool read_regs(uint8_t reg, uint8_t *dst, size_t len) {
    if (i2c_write_timeout_us(adxl_i2c, ADXL345_ADDR, &reg, 1, true,
                             I2C_TIMEOUT_US) != 1) {
        return false;
    }
    return i2c_read_timeout_us(adxl_i2c, ADXL345_ADDR, dst, len, false,
                               I2C_TIMEOUT_US) == (int)len;
}

static int16_t to_int16(const uint8_t *bytes) {
    return (int16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8));
}

bool adxl345_init(i2c_inst_t *i2c) {
    adxl_i2c = i2c;

    uint8_t id;
    if (!read_regs(REG_DEVID, &id, 1) || id != DEVID) {
        return false;
    }

    // disable sampling, configure, then enable sampling
    return write_reg(REG_POWER_CTL, 0) &&
           write_reg(REG_BW_RATE, BW_RATE_200HZ) &&
           write_reg(REG_DATA_FORMAT,
                     DATA_FORMAT_FULL_RES | DATA_FORMAT_RANGE_16G) &&
           write_reg(REG_POWER_CTL, POWER_CTL_MEASURE);
}

bool adxl345_read(adxl345_accel_t *accel) {
    uint8_t data[6];
    if (!read_regs(REG_DATAX0, data, 6)) {
        return false;
    }

    accel->x = to_int16(&data[0]) * G_PER_LSB;
    accel->y = to_int16(&data[2]) * G_PER_LSB;
    accel->z = to_int16(&data[4]) * G_PER_LSB;
    return true;
}
