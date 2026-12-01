#include "config.h"

#include <ctype.h>
#include <string.h>

static const char* const default_levels[][LEVEL_ROWS] = {
    {"..........", "1111111111", "2222222222", "3333333333", "4444444444", "..........",
     "..........", ".........."},
    {"X..X..X..X", ".55.55.55.", "6..66..66.", ".77.77.77.", "1..11..11.", ".22.22.22.",
     "..........", ".........."},
    {"XXXXXXXXXX", "3.3.3.3.3.", ".4.4.4.4.4", "5.5.5.5.5.", ".6.6.6.6.6", "7.7.7.7.7.",
     "1111111111", ".........."},
};

static uint8_t brick_from_char(char c) {
    if (c >= '1' && c <= '7') {
        return (uint8_t)(c - '0');
    }
    return (c == 'X' || c == 'x') ? 8 : 0;
}

void config_defaults(config_t* cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->ball_speed = 100;
    cfg->paddle_size = 100;
    cfg->ai_skill = 100;
    cfg->pong_win = 7;
    cfg->hockey_win = 5;
    cfg->breakout_lives = 3;
    cfg->racing_lives = 3;
    cfg->tilt_gain = 180;
    cfg->tilt_invert_x = false;
    cfg->tilt_invert_y = false;

    cfg->level_count = (int)(sizeof(default_levels) / sizeof(default_levels[0]));
    for (int l = 0; l < cfg->level_count; ++l) {
        for (int r = 0; r < LEVEL_ROWS; ++r) {
            for (int c = 0; c < LEVEL_COLS; ++c) {
                cfg->levels[l][r][c] = brick_from_char(default_levels[l][r][c]);
            }
        }
    }
}

static int clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static bool set_value(config_t* cfg, const char* key, int v) {
    if (strcmp(key, "ball_speed") == 0) {
        cfg->ball_speed = clampi(v, 50, 200);
    }
    else if (strcmp(key, "paddle_size") == 0) {
        cfg->paddle_size = clampi(v, 50, 200);
    }
    else if (strcmp(key, "ai_skill") == 0) {
        cfg->ai_skill = clampi(v, 50, 200);
    }
    else if (strcmp(key, "pong_win") == 0) {
        cfg->pong_win = clampi(v, 1, 21);
    }
    else if (strcmp(key, "hockey_win") == 0) {
        cfg->hockey_win = clampi(v, 1, 15);
    }
    else if (strcmp(key, "breakout_lives") == 0) {
        cfg->breakout_lives = clampi(v, 1, 9);
    }
    else if (strcmp(key, "racing_lives") == 0) {
        cfg->racing_lives = clampi(v, 1, 9);
    }
    else if (strcmp(key, "tilt_gain") == 0) {
        cfg->tilt_gain = clampi(v, 50, 400);
    }
    else if (strcmp(key, "tilt_invert_x") == 0) {
        cfg->tilt_invert_x = v != 0;
    }
    else if (strcmp(key, "tilt_invert_y") == 0) {
        cfg->tilt_invert_y = v != 0;
    }
    else {
        return false; // unknown key
    }
    return true;
}

int config_parse(config_t* cfg, const char* text, size_t len) {
    int applied = 0;
    size_t i = 0;
    while (i < len) {
        // one line at a time
        char key[24];
        size_t k = 0;
        while (i < len && (text[i] == ' ' || text[i] == '\t')) {
            ++i;
        }
        while (i < len && (isalnum((unsigned char)text[i]) || text[i] == '_')) {
            if (k < sizeof(key) - 1) {
                key[k++] = (char)tolower((unsigned char)text[i]);
            }
            ++i;
        }
        key[k] = '\0';
        while (i < len && (text[i] == ' ' || text[i] == '\t' || text[i] == '=')) {
            ++i;
        }
        bool have_digit = false, negative = false;
        int value = 0;
        if (i < len && text[i] == '-') {
            negative = true;
            ++i;
        }
        while (i < len && isdigit((unsigned char)text[i])) {
            if (value < 100000) {
                value = value * 10 + (text[i] - '0');
            }
            have_digit = true;
            ++i;
        }
        if (k > 0 && have_digit && set_value(cfg, key, negative ? -value : value)) {
            ++applied;
        }
        while (i < len && text[i] != '\n') { // skip the rest, including comments
            ++i;
        }
        ++i;
    }
    return applied;
}

int config_parse_levels(config_t* cfg, const char* text, size_t len) {
    static uint8_t parsed[MAX_LEVELS][LEVEL_ROWS][LEVEL_COLS]; // too big for the stack
    memset(parsed, 0, sizeof(parsed));
    int level = 0, row = 0;
    bool level_has_bricks = false;
    size_t i = 0;

    while (i <= len && level < MAX_LEVELS) {
        // collect one line
        char line[LEVEL_COLS + 1];
        int n = 0;
        bool comment = false, separator = false, first = true;
        while (i < len && text[i] != '\n') {
            char c = text[i++];
            if (c == '\r' || c == ' ' || c == '\t') {
                continue;
            }
            if (first && c == '#') {
                comment = true;
            }
            if (first && c == '-') {
                separator = true;
            }
            first = false;
            if (!comment && !separator && n < LEVEL_COLS) {
                line[n++] = c;
            }
        }
        bool at_end = i >= len;
        ++i;

        if (!comment && !separator && n > 0 && row < LEVEL_ROWS) {
            for (int c = 0; c < n; ++c) {
                parsed[level][row][c] = brick_from_char(line[c]);
                level_has_bricks |= parsed[level][row][c] != 0;
            }
            ++row;
        }
        bool level_ends = separator || (!comment && n == 0) || at_end;
        if (level_ends && row > 0) {
            if (level_has_bricks) {
                ++level;
            }
            else {
                memset(parsed[level], 0, sizeof(parsed[level]));
            }
            row = 0;
            level_has_bricks = false;
        }
        if (at_end) {
            break;
        }
    }
    if (level > 0) {
        memcpy(cfg->levels, parsed, sizeof(parsed));
        cfg->level_count = level;
    }
    return level;
}
