#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"
#include "games/game.h"
#include "pad.h"
#include "scores.h"

// the console itself: game menu, pause, controller-lost screen, results and high scores
// pure logic and canvas drawing; main.c connects it to the hardware

#define MENU_ITEMS (SCORE_GAMES + 1) // the four games plus "calibrate"

typedef enum {
    APP_MENU,
    APP_PLAY,
    APP_PAUSE,
    APP_LINK_LOST, // controller disappeared mid-game: frozen until it returns
    APP_OVER,
    APP_CALIBRATE,
} app_state_t;

typedef struct {
    app_state_t state;
    const config_t* cfg;
    int sel;  // highlighted menu item
    int game; // game being played
    uint32_t hi[SCORE_GAMES];
    int last_score;
    bool won, new_hi;
    bool with_controller; // a controller has been seen during this game
    bool sd_ok;           // set by main.c, shown on screen
    int timer;
    uint32_t ticks;

    // requests for main.c, which clears them after acting
    uint32_t sfx;        // SFX_BIT()s to send to the handheld
    bool save_scores;    // hi[] changed
    bool send_calibrate; // tell the handheld to re-centre
    bool entered_menu;   // good moment to retry the SD card
} app_t;

void app_init(app_t* app, const config_t* cfg);
void app_step(app_t* app, const pad_t* pad); // one 60 Hz tick
void app_draw(const app_t* app, const pad_t* pad);

#endif
