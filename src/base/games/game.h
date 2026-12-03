#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>

#include "canvas.h"
#include "config.h"

// every game is pure logic plus canvas drawing, with no hardware access

#define HUD_HEIGHT  16         // status bar along the top, drawn by the app
#define PLAY_TOP    HUD_HEIGHT // games draw below this line
#define PLAY_HEIGHT (CANVAS_HEIGHT - PLAY_TOP)

// sound effect ids sent to the handheld over UART
enum {
    SFX_HIT = 1,    // ball on paddle or mallet
    SFX_WALL = 2,   // ball on wall
    SFX_POINT = 3,  // point or goal scored
    SFX_LOSE = 4,   // game lost jingle
    SFX_WIN = 5,    // game won jingle
    SFX_SELECT = 6, // menu move
    SFX_START = 7,  // game start jingle
    SFX_BRICK = 8,  // brick destroyed
    SFX_CRASH = 9,  // life lost
};
// games collect the sounds for a tick as a set of bits
#define SFX_BIT(id) (1u << (id))

// what a game sees of the controls each tick
typedef struct {
    float stick_x, stick_y; // -1..1 on each axis (stick_y is 0 without a controller)
    bool has_stick_y;       // false when playing on the two base buttons
    bool a_pressed;         // action button pressed this tick
} game_input_t;

typedef enum { GAME_RUNNING, GAME_WON, GAME_LOST } game_result_t;

typedef struct {
    const char* name;
    const char* score_label; // what the high score counts, e.g. "RALLY"
    void (*start)(const config_t* config, uint32_t random_seed);
    // one 60 Hz tick. adds the SFX_BIT()s of any sounds to *sounds
    game_result_t (*step)(const game_input_t* input, uint32_t* sounds);
    void (*draw)();
    int (*score)(); // compared against the saved high score
} game_t;

extern const game_t pong_game, breakout_game, racing_game, hockey_game;

// helpers shared by the games

static inline float clampf(float value, float min, float max) {
    if (value < min) {
        return min;
    }
    if (value > max) {
        return max;
    }
    return value;
}

static inline float absf(float value) {
    return value < 0 ? -value : value;
}

// maps a stick position (-1..1) onto low..high
static inline float stick_to_range(float stick, float low, float high) {
    return low + (stick + 1.0f) * 0.5f * (high - low);
}

static inline bool boxes_overlap(float ax, float ay, float a_width, float a_height, float bx,
                                 float by, float b_width, float b_height) {
    return ax < bx + b_width && ax + a_width > bx && ay < by + b_height && ay + a_height > by;
}

// small pseudo-random number generator: each game keeps its own state
static inline uint32_t random_next(uint32_t* state) {
    *state = *state * 1664525u + 1013904223u;
    return *state >> 8;
}

// 0..limit-1
static inline uint32_t random_below(uint32_t* state, uint32_t limit) {
    return random_next(state) % limit;
}

#endif
