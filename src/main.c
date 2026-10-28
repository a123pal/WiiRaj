#include <stdio.h>
#include <math.h>

#include "pico/stdlib.h"
#include "hardware/i2c.h"

#include "adxl345.h"

#define ADXL_I2C      i2c1
#define ADXL_SDA_PIN  6
#define ADXL_SCL_PIN  7
#define ADXL_I2C_RATE (400 * 1000)

#define SAMPLE_PERIOD_US (100 * 1000)

static void i2c_bus_init(void) {
    i2c_init(ADXL_I2C, ADXL_I2C_RATE);
    gpio_set_function(ADXL_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(ADXL_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(ADXL_SDA_PIN);
    gpio_pull_up(ADXL_SCL_PIN);
}

int main() {
    stdio_init_all();
    sleep_ms(2000);

    i2c_bus_init();

    while (!adxl345_init(ADXL_I2C)) {
        printf("ADXL345 not detected\n");
        sleep_ms(1000);
    }

    printf("time_ms,x_g,y_g,z_g,mag_g\n");

    while (true) {
        absolute_time_t next_sample = make_timeout_time_us(SAMPLE_PERIOD_US);

        adxl345_accel_t a;

        if (adxl345_read(&a)) {
            float magnitude = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z);
            printf("%lu,%.4f,%.4f,%.4f,%.4f\n",
                   (unsigned long)to_ms_since_boot(get_absolute_time()), a.x,
                   a.y, a.z, magnitude);
        } else {
            printf("ADXL345 read failed\n");
        }

        sleep_until(next_sample);
    }
}
