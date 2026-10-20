#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"

#define SPI_PORT spi0

#define PIN_SCK  2
#define PIN_MOSI 3
#define PIN_MISO 4
#define PIN_CS   5

#define ADXL345_DEVID 0x00

uint8_t adxl_read_register(uint8_t reg) {
    uint8_t command = reg | 0x80;
    uint8_t value = 0;

    gpio_put(PIN_CS, 0);

    spi_write_blocking(SPI_PORT, &command, 1);
    spi_read_blocking(SPI_PORT, 0x00, &value, 1);

    gpio_put(PIN_CS, 1);

    return value;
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

    while (true) {
        uint8_t device_id = adxl_read_register(ADXL345_DEVID);

        printf("ADXL345 Device ID: 0x%02X\n", device_id);

        sleep_ms(1000);
    }
}