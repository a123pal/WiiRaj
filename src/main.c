#include <stdio.h>
#include <stdint.h>

#include "pico/stdlib.h"
#include "adxl345.h"
#include "motion.h"

#define REG_DEVID 0x00
#define SAMPLE_PERIOD_US 10000

int main(void) {
    stdio_init_all();
    adxl345_init();

    sleep_ms(2000);

    uint8_t id = 0;

    if (adxl345_read_register(REG_DEVID, &id) != 0 ||
        id != 0xE5) {

        printf("ADXL345 not detected\n");

        while (true) {
            sleep_ms(1000);
        }
    }

    printf("ADXL345 detected: 0x%02X\n", id);

    if (adxl345_configure() != 0) {
        printf("ADXL345 configuration failed\n");

        while (true) {
            sleep_ms(1000);
        }
    }

    printf("Keep controller flat and stationary\n");
    sleep_ms(2000);

    printf("Calibrating...\n");

    if (motion_calibrate() != 0) {
        printf("Calibration failed\n");

        while (true) {
            sleep_ms(1000);
        }
    }

    printf("Calibration complete\n");

    int previous_direction = -1;

    uint64_t next_sample = time_us_64();

    while (true) {
        float x, y, z;

        if (motion_read(&x, &y, &z) == 0) {
            motion_direction_t direction =
                motion_get_direction(x, y);

            // Print only when the direction changes
            if ((int)direction != previous_direction) {
                switch (direction) {
                    case MOTION_NEUTRAL:
                        printf("NEUTRAL\n");
                        break;

                    case MOTION_LEFT:
                        printf("LEFT\n");
                        break;

                    case MOTION_RIGHT:
                        printf("RIGHT\n");
                        break;

                    case MOTION_UP:
                        printf("UP\n");
                        break;

                    case MOTION_DOWN:
                        printf("DOWN\n");
                        break;
                }

                previous_direction = (int)direction;
            }
        } else {
            printf("Acceleration read failed\n");
        }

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