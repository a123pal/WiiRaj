#include <stdio.h>
#include <stdlib.h>

#include "hardware/clocks.h"
#include "pico/stdlib.h"

#include "log.h"
#include "pins.h"
#include "link.h"
#include "sd.h"
#include "canvas.h"
#include "video/video.h"

#define LINK_UART      uart1
#define LINK_UART_RATE 115200

#define SD_SPI spi1

#define POLL_PERIOD_US  16667 // 60Hz
#define LOG_EVERY_POLLS 6     // 10Hz

static void link_uart_init() {
    uart_init(LINK_UART, LINK_UART_RATE);
    gpio_set_function(LINK_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(LINK_RX_PIN, GPIO_FUNC_UART);
    gpio_pull_up(LINK_RX_PIN);
}

static void sd_spi_init() {
    gpio_set_function(SD_MISO_PIN, GPIO_FUNC_SPI);
    gpio_set_function(SD_SCK_PIN, GPIO_FUNC_SPI);
    gpio_set_function(SD_MOSI_PIN, GPIO_FUNC_SPI);
    gpio_pull_up(SD_MISO_PIN); // weak, external 10k still required

    gpio_init(SD_CS_PIN);
    gpio_put(SD_CS_PIN, 1);
    gpio_set_dir(SD_CS_PIN, GPIO_OUT);
}

// boot counter on the card (to show mount read and write work)
static void sd_boot_test() {
    FRESULT res = sd_mount();
    printf("sd mount: %d\n", res);
    if (res != FR_OK) {
        return;
    }

    FIL file;
    char line[16];
    unsigned long boots = 0;
    if (f_open(&file, "BOOTS.TXT", FA_READ) == FR_OK) {
        if (f_gets(line, sizeof(line), &file)) {
            boots = strtoul(line, NULL, 10);
        }
        f_close(&file);
    }

    boots++;
    res = f_open(&file, "BOOTS.TXT", FA_WRITE | FA_CREATE_ALWAYS);
    if (res == FR_OK) {
        f_printf(&file, "%lu\n", boots);
        res = f_close(&file);
    }
    printf("sd boots: %lu (write result %d)\n", boots, res);
}

int main() {
#ifdef VIDEO_60HZ
    // 126 MHz system clock -> 25.2 MHz pixel clock -> standard 640x480 at 60 Hz
    // the default 150 MHz gives a 30 MHz pixel clock, about 71 Hz, which some displays reject
    set_sys_clock_khz(126000, true);
#endif
    stdio_init_all();

    // picture first, so an sd or link problem doesn't look like a video problem
    video_init();
    canvas_clear(C_BLACK);
    canvas_text_center(100, "WIIRAJ", 4, C_YELLOW);
    canvas_text_center(140, "HSTX VIDEO OK", 1, C_GRAY);
    canvas_present();

    link_uart_init();
    sd_spi_init();
    sd_init(SD_SPI, SD_CS_PIN, SD_MOSI_PIN);

    if (LOG_ENABLED) {
        sd_boot_test();
    }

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
