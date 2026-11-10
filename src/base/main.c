#include <stdio.h>

#include "pico/stdlib.h"

#include "log.h"
#include "pins.h"
#include "link.h"

#define LINK_UART      uart1
#define LINK_UART_RATE 115200

#define POLL_PERIOD_US 16667 // 60Hz

static void link_uart_init() {
    uart_init(LINK_UART, LINK_UART_RATE);
    gpio_set_function(LINK_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(LINK_RX_PIN, GPIO_FUNC_UART);
    gpio_pull_up(LINK_RX_PIN);
}

int main() {
    stdio_init_all();
    link_uart_init();
    link_init(LINK_UART);

    while (true) {
        absolute_time_t next_poll = make_timeout_time_us(POLL_PERIOD_US);
        link_poll();

        sleep_until(next_poll);
    }
}
