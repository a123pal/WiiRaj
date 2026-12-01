#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// settings and breakout levels: built-in defaults unless the sd card has
// WIIRAJ.CFG (settings) and LEVELS.TXT (levels)

#define LEVEL_COLS 10
#define LEVEL_ROWS 8
#define MAX_LEVELS 8

typedef struct {
    // percentages are relative to the built-in behaviour (100 = unchanged)
    int ball_speed;    // 50..200  ball / puck / road speed
    int paddle_size;   // 50..200  Pong and Breakout paddle size
    int ai_skill;      // 50..200  computer opponent speed
    int pong_win;      // 1..21    points to win Pong
    int hockey_win;    // 1..15    goals to win Air Hockey
    int breakout_lives; // 1..9
    int racing_lives;  // 1..9
    int tilt_gain;     // 50..400  controller sensitivity
    bool tilt_invert_x, tilt_invert_y;

    int level_count; // breakout levels, 1..MAX_LEVELS
    // 0 = empty, 1..7 = coloured brick, 8 = hard brick (two hits)
    uint8_t levels[MAX_LEVELS][LEVEL_ROWS][LEVEL_COLS];
    bool cfg_from_sd, levels_from_sd; // shown on the menu so you can see the card was read
} config_t;

void config_defaults(config_t* cfg);
// parses "key = value" lines, '#' starts a comment, unknown keys are ignored
// returns the number of settings applied
int config_parse(config_t* cfg, const char* text, size_t len);
// parses level rows made of ".1234567X", a blank line or a line starting with '-' ends a level
// returns the number of levels read (0 leaves the existing levels alone)
int config_parse_levels(config_t* cfg, const char* text, size_t len);

#endif
