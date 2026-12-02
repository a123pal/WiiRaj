#include <stdio.h>

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/uart.h"

#include "log.h"
#include "pins.h"
#include "adxl345.h"
#include "tilt.h"
#include "link.h"

#define ADXL_I2C       i2c0
#define ADXL_I2C_RATE  (100 * 1000)
#define ADXL_SETTLE_MS 500

#define LINK_UART      uart1
#define LINK_UART_RATE 115200

#define CONTROL_PERIOD_US  (10 * 1000)
#define BUTTON_DEBOUNCE_MS 20

#define BUTTON_A_MASK (1u << 0)
#define BUTTON_B_MASK (1u << 1)

typedef struct {
    bool stable;
    bool last_raw;
    uint32_t last_change_ms;
} button_state_t;

static button_state_t button_a;
static button_state_t button_b;

static void buttons_init() {
    gpio_init(BUTTON_A_PIN);
    gpio_set_dir(BUTTON_A_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_A_PIN);

    gpio_init(BUTTON_B_PIN);
    gpio_set_dir(BUTTON_B_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_B_PIN);
}

static bool button_update(button_state_t* button, uint pin) {
    bool raw = !gpio_get(pin);
    uint32_t now = to_ms_since_boot(get_absolute_time());

    if (raw != button->last_raw) {
        button->last_raw = raw;
        button->last_change_ms = now;
    }

    if (now - button->last_change_ms >= BUTTON_DEBOUNCE_MS) {
        button->stable = raw;
    }

    return button->stable;
}

static uint8_t buttons_read() {
    uint8_t mask = 0;

    if (button_update(&button_a, BUTTON_A_PIN)) {
        mask |= BUTTON_A_MASK;
    }

    if (button_update(&button_b, BUTTON_B_PIN)) {
        mask |= BUTTON_B_MASK;
    }

    return mask;
}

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

static void calibrate_orientation(tilt_state_t* tilt_state) {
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

    tilt_set_neutral(tilt_state);
}

int main() {
    stdio_init_all();
    sleep_ms(2000);

    i2c_bus_init();
    link_uart_init();
    buttons_init();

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

    uint8_t prev_buttons = 0;

    if (LOG_ENABLED) {
        printf("Controller ready\n");
    }

    while (true) {
        absolute_time_t next_sample = make_timeout_time_us(CONTROL_PERIOD_US);

        adxl345_accel_t a;

        link_poll();

        if (link_take_calibrate()) {
            tilt_set_neutral(&tilt_state);
        }

        uint8_t buttons = buttons_read();

        if (LOG_ENABLED && buttons != prev_buttons) {
            printf("A: %d | B: %d | Mask: 0x%02X\n", !!(buttons & BUTTON_A_MASK),
                   !!(buttons & BUTTON_B_MASK), (unsigned int)buttons);
        }

        prev_buttons = buttons;

        if (adxl345_read(&a)) {
            tilt_input_t tilt_input = tilt_update(&tilt_state, &a);

            link_send_state(&tilt_input, buttons);
        }
        else {
            printf("ADXL345 read failed\n");
        }

        sleep_until(next_sample);
    }
}