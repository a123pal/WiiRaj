// WiiRaj base: games over HDMI, settings/levels/high scores on the sd card, controller over uart
#include <stdio.h>

#include "hardware/clocks.h"
#include "pico/stdlib.h"

#include "log.h"
#include "pins.h"
#include "link.h"
#include "sd.h"
#include "app.h"
#include "canvas.h"
#include "config.h"
#include "pad.h"
#include "scores.h"
#include "video/video.h"

#define LINK_UART      uart1
#define LINK_UART_RATE 115200

#define SD_SPI spi1

#define TICK_US         16667 // the games always advance at 60 Hz, whatever the display rate
#define MAX_CATCHUP     3     // game ticks allowed per displayed frame
#define LOG_EVERY_FRAMES 6    // about 10Hz

#define CONFIG_FILE   "WIIRAJ.CFG"
#define LEVELS_FILE   "LEVELS.TXT"
#define SCORES_FILE   "SCORES.BIN"
#define SCORES_BACKUP "SCORES.BAK"

static config_t config;
static app_t app;
static pad_state_t pad_state;
static char file_buf[2048];
static input_t log_input; // latest link input, with button edges kept until logged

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

static void buttons_leds_init() {
    const uint leds[] = {LED_SD_FAIL_PIN, LED_PAD_PIN, LED_ALIVE_PIN};
    for (uint i = 0; i < count_of(leds); ++i) {
        gpio_init(leds[i]);
        gpio_put(leds[i], 0);
        gpio_set_dir(leds[i], GPIO_OUT);
    }
    const uint buttons[] = {BTN_UP_PIN, BTN_DOWN_PIN};
    for (uint i = 0; i < count_of(buttons); ++i) {
        gpio_init(buttons[i]);
        gpio_set_dir(buttons[i], GPIO_IN);
        gpio_pull_down(buttons[i]);
    }
}

// settings, breakout levels and high scores; anything missing keeps its built-in value
static void load_from_sd() {
    config_defaults(&config);
    FRESULT res = sd_mount();
    app.sd_ok = res == FR_OK;
    gpio_put(LED_SD_FAIL_PIN, !app.sd_ok);
    if (LOG_ENABLED) {
        printf("sd mount: %d\n", res);
    }
    if (!app.sd_ok) {
        return;
    }

    int len = sd_read_file(CONFIG_FILE, file_buf, sizeof(file_buf));
    config.cfg_from_sd = len > 0 && config_parse(&config, file_buf, (size_t)len) > 0;
    len = sd_read_file(LEVELS_FILE, file_buf, sizeof(file_buf));
    config.levels_from_sd = len > 0 && config_parse_levels(&config, file_buf, (size_t)len) > 0;

    // scores: use the backup if the main file is missing or fails its CRC
    uint8_t raw[SCORE_FILE_LEN];
    len = sd_read_file(SCORES_FILE, raw, sizeof(raw));
    if (len < 0 || !scores_unpack(raw, (size_t)len, app.hi)) {
        len = sd_read_file(SCORES_BACKUP, raw, sizeof(raw));
        if (len > 0) {
            scores_unpack(raw, (size_t)len, app.hi);
        }
    }
    if (LOG_ENABLED) {
        printf("sd config: %s, levels: %d (%s), high scores: %lu %lu %lu %lu\n",
               config.cfg_from_sd ? "card" : "default", config.level_count,
               config.levels_from_sd ? "card" : "built in", (unsigned long)app.hi[0],
               (unsigned long)app.hi[1], (unsigned long)app.hi[2], (unsigned long)app.hi[3]);
    }
}

static void save_scores() {
    uint8_t raw[SCORE_FILE_LEN];
    scores_pack(app.hi, raw);
    // two copies, written one after the other: a power cut can only damage one of them
    bool ok = sd_write_file(SCORES_FILE, raw, sizeof(raw));
    ok = sd_write_file(SCORES_BACKUP, raw, sizeof(raw)) && ok;
    if (LOG_ENABLED) {
        printf("sd scores: %s\n", ok ? "saved" : "SAVE FAILED");
    }
}

static pad_t read_pad() {
    link_poll();
    input_t input = link_get_input();
    input.pressed |= log_input.pressed;
    input.released |= log_input.released;
    log_input = input;
    pad_raw_t raw = {
        .btn_upper = gpio_get(BTN_UP_PIN),
        .btn_lower = gpio_get(BTN_DOWN_PIN),
        .connected = input.connected,
        .tilt_x = input.tilt_x,
        .tilt_y = input.tilt_y,
        .held = input.held,
    };
    pad_t pad;
    pad_update(&pad_state, &raw, &config, &pad);
    return pad;
}

// sends at most one sound per tick, the most important one first
static void send_sounds(uint32_t sfx) {
    static const uint8_t priority[] = {SFX_WIN,   SFX_LOSE, SFX_START, SFX_POINT, SFX_CRASH,
                                       SFX_BRICK, SFX_HIT,  SFX_WALL,  SFX_SELECT};
    for (uint i = 0; i < count_of(priority); ++i) {
        if (sfx & SFX_BIT(priority[i])) {
            link_send_sfx(priority[i]);
            return;
        }
    }
}

int main() {
#ifdef VIDEO_60HZ
    // 126 MHz system clock -> 25.2 MHz pixel clock -> standard 640x480 at 60 Hz
    // the default 150 MHz gives a 30 MHz pixel clock, about 71 Hz, which some displays reject
    set_sys_clock_khz(126000, true);
#endif
    stdio_init_all();
    buttons_leds_init();

    // picture first, so an sd or link problem doesn't look like a video problem
    video_init();
    canvas_clear(C_BLACK);
    canvas_text_center(100, "WIIRAJ", 4, C_YELLOW);
    canvas_text_center(140, "READING SD CARD", 1, C_GRAY);
    canvas_present();

    link_uart_init();
    sd_spi_init();
    sd_init(SD_SPI, SD_CS_PIN, SD_MOSI_PIN);
    link_init(LINK_UART);

    pad_init(&pad_state);
    app_init(&app, &config);
    load_from_sd();

    if (LOG_ENABLED) {
        printf("time_ms,connected,held,pressed,released,tilt_x,tilt_y,"
               "inits,version_mismatch,ring_full,crc_errors,bad_packets,seq_gaps,timeouts,"
               "app_state,game\n");
    }

    pad_t pad = {0};
    uint32_t frames = 0;
    absolute_time_t last = get_absolute_time();
    int64_t owed_us = 0;
    while (true) {
        absolute_time_t now = get_absolute_time();
        owed_us += absolute_time_diff_us(last, now);
        last = now;
        if (owed_us > MAX_CATCHUP * TICK_US) {
            owed_us = MAX_CATCHUP * TICK_US; // after a stall (SD write), don't fast-forward
        }
        while (owed_us >= TICK_US) {
            owed_us -= TICK_US;
            pad = read_pad();
            app_step(&app, &pad);
            send_sounds(app.sfx);
            app.sfx = 0;
        }

        app_draw(&app, &pad);
        canvas_present(); // waits for the next displayed frame

        // slower jobs the app asked for
        if (app.send_calibrate) {
            link_send_calibrate();
            app.send_calibrate = false;
        }
        if (app.entered_menu) {
            app.entered_menu = false;
            if (!app.sd_ok) { // card may have been inserted since power-up
                uint32_t keep[SCORE_GAMES];
                for (int i = 0; i < SCORE_GAMES; ++i) {
                    keep[i] = app.hi[i];
                }
                load_from_sd();
                for (int i = 0; i < SCORE_GAMES; ++i) { // never lose a score earned without a card
                    if (keep[i] > app.hi[i]) {
                        app.hi[i] = keep[i];
                        app.save_scores = app.sd_ok;
                    }
                }
            }
        }
        if (app.save_scores) {
            app.save_scores = false;
            if (app.sd_ok) {
                save_scores();
            }
        }

        gpio_put(LED_PAD_PIN, pad.controller);
        gpio_put(LED_ALIVE_PIN, (++frames / 32) & 1);

        if (LOG_ENABLED && frames % LOG_EVERY_FRAMES == 0) {
            input_t input = log_input;
            log_input.pressed = log_input.released = 0;
            link_stats_t stats = link_get_stats();
            unsigned long time = to_ms_since_boot(get_absolute_time());
            printf("%lu,%d,0x%02x,0x%02x,0x%02x,%.3f,%.3f,%lu,%d,%lu,%lu,%lu,%lu,%lu,%d,%d\n", time,
                   input.connected, input.held, input.pressed, input.released, input.tilt_x,
                   input.tilt_y, (unsigned long)stats.inits, stats.version_mismatch,
                   (unsigned long)stats.ring_full, (unsigned long)stats.crc_errors,
                   (unsigned long)stats.bad_packets, (unsigned long)stats.seq_gaps,
                   (unsigned long)stats.timeouts, app.state, app.game);
        }
    }
}
