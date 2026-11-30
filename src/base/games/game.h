#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>

#include "canvas.h"
#include "config.h"

// common shape of every game: pure logic plus canvas drawing, no hardware access

#define HUD_H    16                    // status bar drawn by the app
#define PLAY_TOP HUD_H                 // games draw below this line
#define PLAY_H   (CANVAS_H - PLAY_TOP)

// sound effect ids sent to the handheld over UART (it may map them to tones or tunes)
enum {
    SFX_HIT = 1,    // ball on paddle / mallet
    SFX_WALL = 2,   // ball on wall
    SFX_POINT = 3,  // point or goal scored
    SFX_LOSE = 4,   // game lost jingle
    SFX_WIN = 5,    // game won jingle
    SFX_SELECT = 6, // menu move
    SFX_START = 7,  // game start jingle
    SFX_BRICK = 8,  // brick destroyed
    SFX_CRASH = 9,  // life lost
    SFX_COUNT
};
#define SFX_BIT(id) (1u << (id))

typedef struct {
    float x, y; // stick position, -1..1 on each axis (y is 0 without a controller)
    bool has_y; // false when playing on the two base buttons
    bool a;     // action button pressed this tick
} ctl_t;

typedef enum { GAME_RUNNING, GAME_WON, GAME_LOST } game_result_t;

typedef struct {
    const char* name;
    const char* score_label; // what the high score counts, e.g. "RALLY"
    void (*init)(const config_t* cfg, uint32_t seed);
    game_result_t (*step)(const ctl_t* ctl, uint32_t* sfx); // one 60 Hz tick; ORs SFX_BIT()s
    void (*draw)();
    int (*score)(); // value compared against the saved high score
} game_def_t;

extern const game_def_t pong_game, breakout_game, racing_game, hockey_game;

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
static inline float absf(float v) {
    return v < 0 ? -v : v;
}
// small pseudo-random generator shared by the games
static inline uint32_t rng_next(uint32_t* state) {
    *state = *state * 1664525u + 1013904223u;
    return *state >> 8;
}

#endif
