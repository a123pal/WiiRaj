#include "config.h"

#include <ctype.h>
#include <string.h>

#define LINE_MAX_LENGTH 128 // longer lines are cut short
#define NAME_MAX_LENGTH 23

// settings

typedef struct {
    const char* name; // as written in WIIRAJ.CFG
    size_t offset;    // where the value lives in config_t, must be an int field
    int default_value, min, max;
} setting_t;

static const setting_t settings[] = {
    // name in WIIRAJ.CFG, where it's stored, default, min, max
    {"ball_speed", offsetof(config_t, ball_speed), 100, 50, 200},
    {"paddle_size", offsetof(config_t, paddle_size), 100, 50, 200},
    {"ai_skill", offsetof(config_t, ai_skill), 100, 50, 200},
    {"pong_win", offsetof(config_t, pong_win), 7, 1, 21},
    {"hockey_win", offsetof(config_t, hockey_win), 5, 1, 15},
    {"breakout_lives", offsetof(config_t, breakout_lives), 3, 1, 9},
    {"racing_lives", offsetof(config_t, racing_lives), 3, 1, 9},
    {"tilt_gain", offsetof(config_t, tilt_gain), 180, 50, 400},
    {"tilt_invert_x", offsetof(config_t, tilt_invert_x), 0, 0, 1},
    {"tilt_invert_y", offsetof(config_t, tilt_invert_y), 0, 0, 1},
};
#define SETTING_COUNT (sizeof(settings) / sizeof(settings[0]))

static int* setting_value(config_t* config, const setting_t* setting) {
    return (int*)((char*)config + setting->offset);
}

static const setting_t* find_setting(const char* name) {
    for (size_t i = 0; i < SETTING_COUNT; ++i) {
        if (strcmp(settings[i].name, name) == 0) {
            return &settings[i];
        }
    }
    return NULL;
}

static int clamp_int(int value, int min, int max) {
    if (value < min) {
        return min;
    }
    if (value > max) {
        return max;
    }
    return value;
}

// levels built into the firmware, used when the card has no LEVELS.TXT
static const char* const default_levels[][LEVEL_ROWS] = {
    {"..........", "1111111111", "2222222222", "3333333333", "4444444444", "..........",
     "..........", ".........."},
    {"X..X..X..X", ".55.55.55.", "6..66..66.", ".77.77.77.", "1..11..11.", ".22.22.22.",
     "..........", ".........."},
    {"XXXXXXXXXX", "3.3.3.3.3.", ".4.4.4.4.4", "5.5.5.5.5.", ".6.6.6.6.6", "7.7.7.7.7.",
     "1111111111", ".........."},
};
#define DEFAULT_LEVEL_COUNT (int)(sizeof(default_levels) / sizeof(default_levels[0]))

static uint8_t brick_from_char(char c) {
    if (c >= '1' && c <= '7') {
        return (uint8_t)(c - '0');
    }
    if (c == 'X' || c == 'x') {
        return BRICK_HARD;
    }
    return BRICK_NONE;
}

void config_defaults(config_t* config) {
    memset(config, 0, sizeof(*config));
    for (size_t i = 0; i < SETTING_COUNT; ++i) {
        *setting_value(config, &settings[i]) = settings[i].default_value;
    }

    config->level_count = DEFAULT_LEVEL_COUNT;
    for (int level = 0; level < DEFAULT_LEVEL_COUNT; ++level) {
        for (int row = 0; row < LEVEL_ROWS; ++row) {
            for (int column = 0; column < LEVEL_COLUMNS; ++column) {
                char c = default_levels[level][row][column];
                config->levels[level][row][column] = brick_from_char(c);
            }
        }
    }
}

// reading text files

// copies the line starting at *position into line (without the newline) and moves *position
// to the start of the next line. returns false when there are no lines left
static bool read_line(const char* text, size_t length, size_t* position, char* line,
                      size_t line_size) {
    if (*position >= length) {
        return false;
    }
    size_t line_length = 0;
    while (*position < length && text[*position] != '\n') {
        if (line_length + 1 < line_size) {
            line[line_length++] = text[*position];
        }
        ++*position;
    }
    line[line_length] = '\0';
    ++*position; // past the newline
    return true;
}

static bool is_blank(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

static const char* skip_blanks(const char* text) {
    while (*text == ' ' || *text == '\t') {
        ++text;
    }
    return text;
}

// settings file

// splits a "name = number" line, lowercasing the name. false for comments, blank lines and
// anything else that doesn't fit the pattern
static bool split_setting_line(const char* line, char name[NAME_MAX_LENGTH + 1], int* value) {
    const char* c = skip_blanks(line);

    int name_length = 0;
    while (isalnum((unsigned char)*c) || *c == '_') {
        if (name_length < NAME_MAX_LENGTH) {
            name[name_length++] = (char)tolower((unsigned char)*c);
        }
        ++c;
    }
    name[name_length] = '\0';

    while (*c == ' ' || *c == '\t' || *c == '=') {
        ++c;
    }

    bool negative = *c == '-';
    if (negative) {
        ++c;
    }
    if (!isdigit((unsigned char)*c)) {
        return false;
    }
    int number = 0;
    while (isdigit((unsigned char)*c)) {
        if (number < 100000) { // stop growing long before it could overflow
            number = number * 10 + (*c - '0');
        }
        ++c;
    }
    *value = negative ? -number : number;
    return name_length > 0;
}

int config_parse_settings(config_t* config, const char* text, size_t length) {
    int settings_applied = 0;
    size_t position = 0;
    char line[LINE_MAX_LENGTH];

    while (read_line(text, length, &position, line, sizeof(line))) {
        char name[NAME_MAX_LENGTH + 1];
        int value;
        if (!split_setting_line(line, name, &value)) {
            continue;
        }
        const setting_t* setting = find_setting(name);
        if (setting) {
            *setting_value(config, setting) = clamp_int(value, setting->min, setting->max);
            ++settings_applied;
        }
    }
    return settings_applied;
}

// levels file

typedef struct {
    uint8_t levels[MAX_LEVELS][LEVEL_ROWS][LEVEL_COLUMNS];
    int finished_levels;
    int rows_in_level; // rows read so far for the level being read
    bool level_has_bricks;
} level_reader_t;

static void add_level_row(level_reader_t* reader, const char* row_text, int row_length) {
    if (reader->rows_in_level == LEVEL_ROWS) {
        return; // extra rows are ignored
    }
    uint8_t* row = reader->levels[reader->finished_levels][reader->rows_in_level];
    for (int column = 0; column < row_length; ++column) {
        row[column] = brick_from_char(row_text[column]);
        if (row[column] != BRICK_NONE) {
            reader->level_has_bricks = true;
        }
    }
    ++reader->rows_in_level;
}

// a level with no bricks at all is dropped
static void finish_level(level_reader_t* reader) {
    if (reader->rows_in_level == 0) {
        return;
    }
    if (reader->level_has_bricks) {
        ++reader->finished_levels;
    }
    else {
        memset(reader->levels[reader->finished_levels], BRICK_NONE, sizeof(reader->levels[0]));
    }
    reader->rows_in_level = 0;
    reader->level_has_bricks = false;
}

// copies the line without blanks, keeping at most max_length characters. returns how many
static int remove_blanks(const char* line, char* out, int max_length) {
    int out_length = 0;
    for (; *line && out_length < max_length; ++line) {
        if (!is_blank(*line)) {
            out[out_length++] = *line;
        }
    }
    return out_length;
}

int config_parse_levels(config_t* config, const char* text, size_t length) {
    static level_reader_t reader; // too big for the stack
    memset(&reader, 0, sizeof(reader));
    size_t position = 0;
    char line[LINE_MAX_LENGTH];

    while (reader.finished_levels < MAX_LEVELS &&
           read_line(text, length, &position, line, sizeof(line))) {
        char row_text[LEVEL_COLUMNS];
        int row_length = remove_blanks(line, row_text, LEVEL_COLUMNS);

        bool is_comment = row_length > 0 && row_text[0] == '#';
        bool is_separator = row_length > 0 && row_text[0] == '-';
        bool is_empty = row_length == 0;

        if (is_comment) {
            continue;
        }
        if (is_separator || is_empty) {
            finish_level(&reader);
            continue;
        }
        add_level_row(&reader, row_text, row_length);
    }
    finish_level(&reader); // the file can end without a separator

    if (reader.finished_levels == 0) {
        return 0;
    }
    memcpy(config->levels, reader.levels, sizeof(reader.levels));
    config->level_count = reader.finished_levels;
    return reader.finished_levels;
}
