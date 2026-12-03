// WiiRaj base: games over HDMI, settings/levels/high scores on the SD card, controller over UART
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

#define TICK_US     16667  // the games always run at 60 ticks a second, whatever the display rate
#define MAX_CATCHUP 3      // game ticks allowed per displayed frame
#define LOG_EVERY_FRAMES 6 // about 10 Hz

#define SETTINGS_FILE      "WIIRAJ.CFG"
#define LEVELS_FILE        "LEVELS.TXT"
#define SCORES_FILE        "SCORES.BIN"
#define SCORES_BACKUP_FILE "SCORES.BAK"

static config_t config;
static app_t app;
static pad_state_t pad_state;
static char file_buffer[2048];
// the latest controller input, with button presses/releases kept until they've been logged
static input_t input_for_log;
// game time that hasn't been run yet (see run_game_ticks)
static absolute_time_t last_frame_time;
static int64_t time_owed_us;

// setup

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
    gpio_pull_up(SD_MISO_PIN); // weak, the external 10k is still required

    gpio_init(SD_CS_PIN);
    gpio_put(SD_CS_PIN, 1);
    gpio_set_dir(SD_CS_PIN, GPIO_OUT);
}

static void buttons_and_leds_init() {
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

// shown while the SD card is read. video comes first, so an SD card or controller problem
// doesn't look like a video problem
static void show_boot_screen() {
    canvas_clear(COLOR_BLACK);
    canvas_text_centered(100, "WIIRAJ", 4, COLOR_YELLOW);
    canvas_text_centered(140, "READING SD CARD", 1, COLOR_GRAY);
    canvas_present();
}

// SD card

static void load_settings_and_levels() {
    int length = sd_read_file(SETTINGS_FILE, file_buffer, sizeof(file_buffer));
    config.settings_from_card =
        length > 0 && config_parse_settings(&config, file_buffer, (size_t)length) > 0;

    length = sd_read_file(LEVELS_FILE, file_buffer, sizeof(file_buffer));
    config.levels_from_card =
        length > 0 && config_parse_levels(&config, file_buffer, (size_t)length) > 0;
}

// uses the backup if the main file is missing or fails its CRC
static void load_high_scores() {
    uint8_t file[SCORE_FILE_LEN];
    int length = sd_read_file(SCORES_FILE, file, sizeof(file));
    if (length >= 0 && scores_unpack(file, (size_t)length, app.high_scores)) {
        return;
    }
    length = sd_read_file(SCORES_BACKUP_FILE, file, sizeof(file));
    if (length > 0) {
        scores_unpack(file, (size_t)length, app.high_scores);
    }
}

static void log_sd_card_contents() {
    printf("sd config: %s, levels: %d (%s), high scores: %lu %lu %lu %lu\n",
           config.settings_from_card ? "card" : "default", config.level_count,
           config.levels_from_card ? "card" : "built in", (unsigned long)app.high_scores[0],
           (unsigned long)app.high_scores[1], (unsigned long)app.high_scores[2],
           (unsigned long)app.high_scores[3]);
}

// settings, breakout levels and high scores. anything missing keeps its built-in value
static void load_from_sd_card() {
    config_defaults(&config);
    FRESULT result = sd_mount();
    app.sd_card_ok = result == FR_OK;
    gpio_put(LED_SD_FAIL_PIN, !app.sd_card_ok);
    if (LOG_ENABLED) {
        printf("sd mount: %d\n", result);
    }
    if (!app.sd_card_ok) {
        return;
    }

    load_settings_and_levels();
    load_high_scores();
    if (LOG_ENABLED) {
        log_sd_card_contents();
    }
}

// writes two copies, one after the other, so a power cut can only damage one of them
static void save_high_scores() {
    uint8_t file[SCORE_FILE_LEN];
    scores_pack(app.high_scores, file);
    bool saved = sd_write_file(SCORES_FILE, file, sizeof(file));
    saved = sd_write_file(SCORES_BACKUP_FILE, file, sizeof(file)) && saved;
    if (LOG_ENABLED) {
        printf("sd scores: %s\n", saved ? "saved" : "SAVE FAILED");
    }
}

// for a card put in after power-up. scores earned without a card are kept
static void retry_sd_card() {
    uint32_t scores_before[SCORE_GAMES];
    for (int game = 0; game < SCORE_GAMES; ++game) {
        scores_before[game] = app.high_scores[game];
    }

    load_from_sd_card();

    for (int game = 0; game < SCORE_GAMES; ++game) {
        if (scores_before[game] > app.high_scores[game]) {
            app.high_scores[game] = scores_before[game];
            app.high_scores_changed = app.sd_card_ok;
        }
    }
}

// controls and sound

static pad_t read_pad() {
    link_poll();
    input_t input = link_get_input();
    input.pressed |= input_for_log.pressed;
    input.released |= input_for_log.released;
    input_for_log = input;

    raw_input_t raw = {
        .up_button = gpio_get(BTN_UP_PIN),
        .down_button = gpio_get(BTN_DOWN_PIN),
        .controller_connected = input.connected,
        .tilt_x = input.tilt_x,
        .tilt_y = input.tilt_y,
        .controller_buttons = input.held,
    };
    pad_t pad;
    pad_update(&pad_state, &raw, &config, &pad);
    return pad;
}

// sends at most one sound per tick, the most important one
static void send_most_important_sound(uint32_t sounds) {
    static const uint8_t most_important_first[] = {SFX_WIN,   SFX_LOSE,  SFX_START,
                                                   SFX_POINT, SFX_CRASH, SFX_BRICK,
                                                   SFX_HIT,   SFX_WALL,  SFX_SELECT};
    for (uint i = 0; i < count_of(most_important_first); ++i) {
        uint8_t sound = most_important_first[i];
        if (sounds & SFX_BIT(sound)) {
            link_send_sfx(sound);
            return;
        }
    }
}

// main loop

// runs as many 60 Hz game ticks as the time since the last frame calls for
static void run_game_ticks(pad_t* pad) {
    absolute_time_t now = get_absolute_time();
    time_owed_us += absolute_time_diff_us(last_frame_time, now);
    last_frame_time = now;
    if (time_owed_us > MAX_CATCHUP * TICK_US) {
        time_owed_us = MAX_CATCHUP * TICK_US; // after a stall (an SD write), don't fast-forward
    }

    while (time_owed_us >= TICK_US) {
        time_owed_us -= TICK_US;
        *pad = read_pad();
        app_step(&app, pad);
        send_most_important_sound(app.sounds_to_send);
        app.sounds_to_send = 0;
    }
}

// slower jobs the app asked for, done between frames
static void handle_app_requests() {
    if (app.calibrate_requested) {
        app.calibrate_requested = false;
        link_send_calibrate();
    }
    if (app.menu_just_opened) {
        app.menu_just_opened = false;
        if (!app.sd_card_ok) {
            retry_sd_card();
        }
    }
    if (app.high_scores_changed) {
        app.high_scores_changed = false;
        if (app.sd_card_ok) {
            save_high_scores();
        }
    }
}

static void update_leds(const pad_t* pad, uint32_t frame_count) {
    gpio_put(LED_PAD_PIN, pad->controller_connected);
    gpio_put(LED_ALIVE_PIN, (frame_count / 32) & 1); // blinks about once a second
}

static void log_header() {
    printf("time_ms,connected,held,pressed,released,tilt_x,tilt_y,"
           "inits,version_mismatch,ring_full,crc_errors,bad_packets,seq_gaps,timeouts,"
           "app_state,game\n");
}

static void log_status() {
    input_t input = input_for_log;
    input_for_log.pressed = 0;
    input_for_log.released = 0;
    link_stats_t stats = link_get_stats();
    unsigned long time_ms = to_ms_since_boot(get_absolute_time());

    printf("%lu,%d,0x%02x,0x%02x,0x%02x,%.3f,%.3f,%lu,%d,%lu,%lu,%lu,%lu,%lu,%d,%d\n", time_ms,
           input.connected, input.held, input.pressed, input.released, input.tilt_x, input.tilt_y,
           (unsigned long)stats.inits, stats.version_mismatch, (unsigned long)stats.ring_full,
           (unsigned long)stats.crc_errors, (unsigned long)stats.bad_packets,
           (unsigned long)stats.seq_gaps, (unsigned long)stats.timeouts, app.screen,
           app.current_game);
}

int main() {
#ifdef VIDEO_60HZ
    // 126 MHz system clock -> 25.2 MHz pixel clock -> standard 640x480 at 60 Hz.
    // the default 150 MHz gives a 30 MHz pixel clock, about 71 Hz, which some displays reject
    set_sys_clock_khz(126000, true);
#endif
    stdio_init_all();
    buttons_and_leds_init();
    video_init();
    show_boot_screen();

    link_uart_init();
    sd_spi_init();
    sd_init(SD_SPI, SD_CS_PIN, SD_MOSI_PIN);
    link_init(LINK_UART);

    pad_init(&pad_state);
    app_init(&app, &config);
    load_from_sd_card();

    if (LOG_ENABLED) {
        log_header();
    }

    pad_t pad = {0};
    uint32_t frame_count = 0;
    last_frame_time = get_absolute_time();
    while (true) {
        run_game_ticks(&pad);
        app_draw(&app, &pad);
        canvas_present(); // waits for the next displayed frame
        handle_app_requests();

        frame_count++;
        update_leds(&pad, frame_count);
        if (LOG_ENABLED && frame_count % LOG_EVERY_FRAMES == 0) {
            log_status();
        }
    }
}
