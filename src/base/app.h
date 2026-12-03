#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"
#include "games/game.h"
#include "pad.h"
#include "scores.h"

// the console itself: game menu, pause, controller-lost screen, results and high scores.
// pure logic and canvas drawing; main.c connects it to the hardware

#define MENU_ITEM_COUNT     (SCORE_GAMES + 1) // the four games, then "calibrate"
#define MENU_CALIBRATE_ITEM SCORE_GAMES

// the numbers show up in the base's log, so new screens go at the end
typedef enum {
    SCREEN_MENU,
    SCREEN_PLAYING,
    SCREEN_PAUSED,
    SCREEN_CONTROLLER_LOST, // controller disappeared mid-game: frozen until it returns
    SCREEN_RESULTS,
    SCREEN_CALIBRATING,
} screen_t;

typedef struct {
    screen_t screen;
    const config_t* config;
    int selected_item; // highlighted menu item
    int current_game;  // index into the game list, also used for high scores
    uint32_t high_scores[SCORE_GAMES];
    uint32_t tick_count;
    int screen_timer; // ticks left before the results screen takes input / calibrating ends
    bool sd_card_ok;  // set by main.c, shown on screen

    // the last game played
    bool controller_used; // a controller was connected at some point during it
    int final_score;
    bool won;
    bool new_high_score;

    // requests for main.c, which clears them after acting on them
    uint32_t sounds_to_send;  // SFX_BIT()s for the handheld
    bool high_scores_changed; // save them to the card
    bool calibrate_requested; // tell the handheld to re-centre
    bool menu_just_opened;    // a good moment to retry the SD card
} app_t;

void app_init(app_t* app, const config_t* config);
// one 60 Hz tick
void app_step(app_t* app, const pad_t* pad);
void app_draw(const app_t* app, const pad_t* pad);

#endif
