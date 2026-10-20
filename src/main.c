#include <stdio.h>
#include <stdint.h>
#include <math.h>

#include "pico/stdlib.h"
#include "hardware/spi.h"

#define SPI_PORT spi0

#define PIN_SCK  2
#define PIN_MOSI 3
#define PIN_MISO 4
#define PIN_CS   5

// ADXL345 registers
#define REG_DEVID        0x00
#define REG_BW_RATE      0x2C
#define REG_POWER_CTL    0x2D
#define REG_DATA_FORMAT  0x31
#define REG_DATAX0       0x32

#define SAMPLE_PERIOD_US 100000

// Full-resolution ADXL345 sensitivity: ~3.9 mg/LSB
#define G_PER_LSB 0.00390625f

void adxl_write_register(uint8_t reg, uint8_t value) {
    uint8_t data[2] = {reg & 0x3F, value};

    gpio_put(PIN_CS, 0);
    spi_write_blocking(SPI_PORT, data, 2);
    gpio_put(PIN_CS, 1);
}

uint8_t adxl_read_register(uint8_t reg) {
    uint8_t command = reg | 0x80;
    uint8_t value = 0;

    gpio_put(PIN_CS, 0);
    spi_write_blocking(SPI_PORT, &command, 1);
    spi_read_blocking(SPI_PORT, 0x00, &value, 1);
    gpio_put(PIN_CS, 1);

    return value;
}

void adxl_read_xyz(float *x, float *y, float *z) {
    uint8_t command = REG_DATAX0 | 0xC0;
    uint8_t data[6];

    gpio_put(PIN_CS, 0);
    spi_write_blocking(SPI_PORT, &command, 1);
    spi_read_blocking(SPI_PORT, 0x00, data, 6);
    gpio_put(PIN_CS, 1);

    int16_t raw_x = (int16_t)(
        (uint16_t)data[0] | ((uint16_t)data[1] << 8)
    );

    int16_t raw_y = (int16_t)(
        (uint16_t)data[2] | ((uint16_t)data[3] << 8)
    );

    int16_t raw_z = (int16_t)(
        (uint16_t)data[4] | ((uint16_t)data[5] << 8)
    );

    *x = raw_x * G_PER_LSB;
    *y = raw_y * G_PER_LSB;
    *z = raw_z * G_PER_LSB;
}

int main() {
    stdio_init_all();
    sleep_ms(2000);

    spi_init(SPI_PORT, 1000 * 1000);
    spi_set_format(SPI_PORT, 8,
                   SPI_CPOL_1, SPI_CPHA_1,
                   SPI_MSB_FIRST);

    gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(PIN_MISO, GPIO_FUNC_SPI);

    gpio_init(PIN_CS);
    gpio_put(PIN_CS, 1);
    gpio_set_dir(PIN_CS, GPIO_OUT);

    uint8_t id = adxl_read_register(REG_DEVID);

    if (id != 0xE5) {
        printf("ADXL345 not detected: 0x%02X\n", id);
        while (true) {
            sleep_ms(1000);
        }
    }

    // Standby before changing configuration
    adxl_write_register(REG_POWER_CTL, 0x00);

    // 200 Hz output data rate
    adxl_write_register(REG_BW_RATE, 0x0B);

    // FULL_RES = 1, range = +/-16g
    adxl_write_register(REG_DATA_FORMAT, 0x0B);

    // Enable measurement mode
    adxl_write_register(REG_POWER_CTL, 0x08);

    sleep_ms(100);

    printf("time_ms,x_g,y_g,z_g,mag_g\n");

    uint64_t next_sample = time_us_64();

    while (true) {
        float x, y, z;

        adxl_read_xyz(&x, &y, &z);

        uint64_t timestamp = time_us_64();

        float magnitude = sqrtf(x*x + y*y + z*z);

        printf("%lu,%.4f,%.4f,%.4f,%.4f\n", (unsigned long)(timestamp / 1000), x, y, z, magnitude);

        next_sample += SAMPLE_PERIOD_US;

        int64_t remaining =
            (int64_t)(next_sample - time_us_64());

        if (remaining > 0) {
            sleep_us((uint64_t)remaining);
        } else {
            next_sample = time_us_64();
        }
    }
}