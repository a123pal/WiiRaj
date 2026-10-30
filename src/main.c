#include <stdio.h>
#include "pico/stdlib.h"
#include "adxl345.h"

#define REG_DEVID 0x00

int main(void) {
    stdio_init_all();
    adxl345_init();

    sleep_ms(2000);

    while (true) {
        uint8_t id = 0;

        int result = adxl345_read_register(REG_DEVID, &id);

        if (result != 0) {
            printf("I2C communication failed\n");
        } else if (id == 0xE5) {
            printf("ADXL345 detected: 0x%02X\n", id);
        } else {
            printf("Unexpected device ID: 0x%02X\n", id);
        }

        sleep_ms(1000);
    }
}