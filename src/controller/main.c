#include <stdio.h>
#include <math.h>

#include "pico/stdlib.h"
#include "hardware/i2c.h"

#include "pins.h"
#include "adxl345.h"
#include "tilt.h"

#define ADXL_I2C      i2c1
#define ADXL_I2C_RATE (400 * 1000)

#define CONTROL_PERIOD_US (10 * 1000) // 100 Hz
#define SETTLE_MS         500

static void i2c_bus_init(void) {
    i2c_init(ADXL_I2C, ADXL_I2C_RATE);
    gpio_set_function(ADXL_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(ADXL_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(ADXL_SDA_PIN);
    gpio_pull_up(ADXL_SCL_PIN);
}

// runs the filter for a moment, then calls that orientation level
static void calibrate_orientation(tilt_state_t* tilt_state) {
    // wait for readings to settle
    absolute_time_t settle_time = make_timeout_time_ms(SETTLE_MS);

    while (!time_reached(settle_time)) {
        absolute_time_t next_sample = make_timeout_time_us(CONTROL_PERIOD_US);
        adxl345_accel_t a;

        if (adxl345_read(&a)) {
            tilt_update(tilt_state, &a);
        }
        else {
            printf("ADXL345 read failed\n");
        }

        sleep_until(next_sample);
    }

    // set neutral orientation
    tilt_set_neutral(tilt_state);
}

int main() {
    stdio_init_all();
    sleep_ms(2000);
    i2c_bus_init();

    while (!adxl345_init(ADXL_I2C)) {
        printf("ADXL345 not detected\n");
        sleep_ms(1000);
    }

    tilt_state_t tilt_state;
    adxl345_accel_t first_accel;
    while (!adxl345_read(&first_accel)) {
        sleep_ms(10);
    }
    tilt_init(&tilt_state, &first_accel);
    calibrate_orientation(&tilt_state);

    printf("time_ms,x_g,y_g,z_g,mag_g\n");
    while (true) {
        absolute_time_t next_sample = make_timeout_time_us(CONTROL_PERIOD_US);
        adxl345_accel_t a;

        if (adxl345_read(&a)) {
            tilt_input_t tilt_input = tilt_update(&tilt_state, &a);
            float magnitude = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z);
            printf("%lu,%.4f,%.4f,%.4f,%.4f\n",
                   (unsigned long)to_ms_since_boot(get_absolute_time()), a.x, a.y, a.z, magnitude);
        }
        else {
            printf("ADXL345 read failed\n");
        }

        sleep_until(next_sample);
    }
}
