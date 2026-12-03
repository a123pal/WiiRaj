#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// game settings and breakout levels. each has a built-in default, which the SD card's
// WIIRAJ.CFG (settings) and LEVELS.TXT (levels) can replace

#define LEVEL_COLUMNS 10
#define LEVEL_ROWS    8
#define MAX_LEVELS    8

// what each square of a breakout level holds
#define BRICK_NONE 0
// 1 to 7 are normal bricks, each a different colour
#define BRICK_HARD    8 // takes two hits
#define BRICK_CRACKED 9 // a hard brick after its first hit

typedef struct {
    // percentages are relative to the built-in behaviour (100 = unchanged)
    int ball_speed;  // ball, puck and road speed
    int paddle_size; // Pong and Breakout paddle
    int ai_skill;    // computer opponent speed
    int pong_win;    // points to win Pong
    int hockey_win;  // goals to win Air Hockey
    int breakout_lives;
    int racing_lives;
    int tilt_gain;     // controller sensitivity
    int tilt_invert_x; // 1 flips left/right
    int tilt_invert_y; // 1 flips forward/back

    int level_count;
    uint8_t levels[MAX_LEVELS][LEVEL_ROWS][LEVEL_COLUMNS]; // BRICK_ values

    // shown on the menu so you can tell the card was read
    bool settings_from_card, levels_from_card;
} config_t;

void config_defaults(config_t* config);

// reads "name = number" lines. '#' starts a comment, unknown names are ignored and
// numbers are limited to each setting's range. returns how many settings were applied
int config_parse_settings(config_t* config, const char* text, size_t length);

// reads level rows made of ".1234567X". a blank line or a line starting with '-' ends a level,
// '#' starts a comment. returns how many levels were read (0 keeps the current levels)
int config_parse_levels(config_t* config, const char* text, size_t length);

#endif
