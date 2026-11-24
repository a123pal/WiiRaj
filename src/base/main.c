#include <stdio.h>

#include "pico/stdlib.h"

#include "log.h"
#include "pins.h"
#include "link.h"

#define LINK_UART      uart1
#define LINK_UART_RATE 115200

#define POLL_PERIOD_US  16667 // 60Hz
#define LOG_EVERY_POLLS 6     // 10Hz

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

    if (LOG_ENABLED) {
        printf("time_ms,connected,held,pressed,released,tilt_x,tilt_y,"
               "inits,version_mismatch,ring_full,crc_errors,bad_packets,seq_gaps,timeouts\n");
    }

    uint32_t polls = 0;
    while (true) {
        absolute_time_t next_poll = make_timeout_time_us(POLL_PERIOD_US);
        link_poll();

        if (LOG_ENABLED && ++polls % LOG_EVERY_POLLS == 0) {
            input_t input = link_get_input();
            link_stats_t stats = link_get_stats();
            unsigned long time = to_ms_since_boot(get_absolute_time());
            printf("%lu,%d,0x%02x,0x%02x,0x%02x,%.3f,%.3f,%lu,%d,%lu,%lu,%lu,%lu,%lu\n", time,
                   input.connected, input.held, input.pressed, input.released, input.tilt_x,
                   input.tilt_y, (unsigned long)stats.inits, stats.version_mismatch,
                   (unsigned long)stats.ring_full, (unsigned long)stats.crc_errors,
                   (unsigned long)stats.bad_packets, (unsigned long)stats.seq_gaps,
                   (unsigned long)stats.timeouts);
        }

        sleep_until(next_poll);
    }
}
