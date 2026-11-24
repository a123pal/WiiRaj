#include <stdio.h>

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/uart.h"

#include "log.h"
#include "pins.h"
#include "adxl345.h"
#include "tilt.h"
#include "link.h"

#define ADXL_I2C       i2c1
#define ADXL_I2C_RATE  (400 * 1000)
#define ADXL_SETTLE_MS 500

#define LINK_UART      uart1
#define LINK_UART_RATE 115200

#define CONTROL_PERIOD_US (10 * 1000) // 100 Hz

static void i2c_bus_init() {
    i2c_init(ADXL_I2C, ADXL_I2C_RATE);
    gpio_set_function(ADXL_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(ADXL_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(ADXL_SDA_PIN);
    gpio_pull_up(ADXL_SCL_PIN);
}

static void link_uart_init() {
    uart_init(LINK_UART, LINK_UART_RATE);
    gpio_set_function(LINK_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(LINK_RX_PIN, GPIO_FUNC_UART);
    gpio_pull_up(LINK_RX_PIN);
}

// runs the filter for a moment, then calls that orientation level
static void calibrate_orientation(tilt_state_t* tilt_state) {
    // wait for readings to settle
    absolute_time_t settle_time = make_timeout_time_ms(ADXL_SETTLE_MS);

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
    link_uart_init();

    while (!adxl345_init(ADXL_I2C)) {
        if (LOG_ENABLED) {
            printf("ADXL345 not detected\n");
        }
        sleep_ms(1000);
    }

    tilt_state_t tilt_state;
    adxl345_accel_t first_accel;
    while (!adxl345_read(&first_accel)) {
        sleep_ms(10);
    }
    tilt_init(&tilt_state, &first_accel);
    calibrate_orientation(&tilt_state);

    link_init(LINK_UART);

    if (LOG_ENABLED) {
        printf("time_ms,raw_x,raw_y,raw_z,filt_x,filt_y,filt_z,in_x,in_y,"
               "calibrates,sfx,last_sfx_id,crc_errors,bad_packets\n");
    }

    while (true) {
        absolute_time_t next_sample = make_timeout_time_us(CONTROL_PERIOD_US);
        adxl345_accel_t a;

        link_poll();

        if (link_take_calibrate()) {
            tilt_set_neutral(&tilt_state);
        }

        if (adxl345_read(&a)) {
            tilt_input_t tilt_input = tilt_update(&tilt_state, &a);

            if (LOG_ENABLED) {
                const adxl345_accel_t* filtered_accel = &tilt_state.filtered_accel;
                link_stats_t stats = link_get_stats();
                unsigned long time = to_ms_since_boot(get_absolute_time());
                printf("%lu,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.3f,%.3f,%lu,%lu,%u,%lu,%lu\n", time,
                       a.x, a.y, a.z, filtered_accel->x, filtered_accel->y, filtered_accel->z,
                       tilt_input.x, tilt_input.y, (unsigned long)stats.calibrates,
                       (unsigned long)stats.sfx, stats.last_sfx_id, (unsigned long)stats.crc_errors,
                       (unsigned long)stats.bad_packets);
            }

            link_send_state(&tilt_input, 0); // 0 as placeholder until buttons exist
        }
        else {
            printf("ADXL345 read failed\n");
        }

        sleep_until(next_sample);
    }
}
