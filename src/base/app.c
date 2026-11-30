#include "app.h"

#include <stdio.h>

static const game_def_t* const games[SCORE_GAMES] = {&pong_game, &breakout_game, &racing_game,
                                                     &hockey_game};

#define RESULT_LOCK_TICKS 60  // result screen ignores buttons at first
#define CALIBRATE_TICKS   120

void app_init(app_t* app, const config_t* cfg) {
    *app = (app_t){0};
    app->cfg = cfg;
    app->state = APP_MENU;
}

static void go_menu(app_t* app) {
    app->state = APP_MENU;
    app->entered_menu = true;
}

static void start_game(app_t* app, const pad_t* pad) {
    app->game = app->sel;
    app->with_controller = pad->controller;
    app->new_hi = false;
    games[app->game]->init(app->cfg, app->ticks * 2654435761u + 1u);
    app->state = APP_PLAY;
    app->sfx |= SFX_BIT(SFX_START);
}

static void finish_game(app_t* app, game_result_t result) {
    app->won = result == GAME_WON;
    app->last_score = games[app->game]->score();
    if (app->last_score > 0 && (uint32_t)app->last_score > app->hi[app->game]) {
        app->hi[app->game] = (uint32_t)app->last_score;
        app->new_hi = true;
        app->save_scores = true;
    }
    app->sfx |= SFX_BIT(app->won ? SFX_WIN : SFX_LOSE);
    app->timer = RESULT_LOCK_TICKS;
    app->state = APP_OVER;
}

void app_step(app_t* app, const pad_t* pad) {
    app->ticks++;

    switch (app->state) {
    case APP_MENU:
        if (pad->next || pad->prev) {
            app->sel = (app->sel + (pad->next ? 1 : MENU_ITEMS - 1)) % MENU_ITEMS;
            app->sfx |= SFX_BIT(SFX_SELECT);
        }
        if (pad->a) {
            if (app->sel < SCORE_GAMES) {
                start_game(app, pad);
            }
            else {
                app->send_calibrate = true;
                app->timer = CALIBRATE_TICKS;
                app->state = APP_CALIBRATE;
                app->sfx |= SFX_BIT(SFX_SELECT);
            }
        }
        break;

    case APP_PLAY: {
        if (pad->controller) {
            app->with_controller = true;
        }
        else if (app->with_controller) { // link dropped: freeze instead of losing the game
            app->state = APP_LINK_LOST;
            break;
        }
        if (pad->home) {
            app->state = APP_PAUSE;
            app->sfx |= SFX_BIT(SFX_SELECT);
            break;
        }
        ctl_t ctl = {pad->x, pad->y, pad->has_y, pad->a};
        game_result_t result = games[app->game]->step(&ctl, &app->sfx);
        if (result != GAME_RUNNING) {
            finish_game(app, result);
        }
        break;
    }

    case APP_PAUSE:
        if (pad->a) {
            app->state = APP_PLAY;
        }
        else if (pad->home) {
            go_menu(app);
        }
        break;

    case APP_LINK_LOST:
        if (pad->controller) {
            app->state = APP_PAUSE; // let the player get ready before it resumes
        }
        else if (pad->home || pad->a || pad->prev || pad->next) { // any base button gives up
            go_menu(app);
        }
        break;

    case APP_OVER:
        if (app->timer > 0) {
            app->timer--;
        }
        else if (pad->a || pad->home) {
            go_menu(app);
        }
        break;

    case APP_CALIBRATE:
        if (--app->timer <= 0) {
            go_menu(app);
        }
        break;
    }
}

static void draw_status(const app_t* app, const pad_t* pad, int right_x, int y) {
    canvas_text_right(right_x, y, pad->controller ? "PAD" : "BTN", 1, pad->controller ? C_GREEN : C_GRAY);
    canvas_text_right(right_x - 24, y, "SD", 1, app->sd_ok ? C_GREEN : C_RED);
}

static void draw_hud(const app_t* app, const pad_t* pad) {
    char buf[24];
    canvas_rect(0, 0, CANVAS_W, HUD_H - 1, C_BLACK);
    canvas_rect(0, HUD_H - 1, CANVAS_W, 1, C_DKGRAY);
    canvas_text(4, 4, games[app->game]->name, 1, C_YELLOW);
    snprintf(buf, sizeof(buf), "%s %d", games[app->game]->score_label, games[app->game]->score());
    canvas_text_center(4, buf, 1, C_WHITE);
    snprintf(buf, sizeof(buf), "HI %lu", (unsigned long)app->hi[app->game]);
    canvas_text_right(CANVAS_W - 50, 4, buf, 1, C_GRAY);
    draw_status(app, pad, CANVAS_W - 4, 4);
}

static void draw_box(int w, int h) {
    int x = (CANVAS_W - w) / 2, y = (CANVAS_H - h) / 2 + 8;
    canvas_rect(x, y, w, h, C_BLACK);
    canvas_frame(x, y, w, h, C_WHITE);
}

static void draw_menu(const app_t* app, const pad_t* pad) {
    char buf[24];
    canvas_clear(C_BLACK);
    canvas_text_center(10, "WIIRAJ", 4, C_YELLOW);
    canvas_rect(40, 44, CANVAS_W - 80, 1, C_DKGRAY);

    for (int i = 0; i < MENU_ITEMS; ++i) {
        int y = 56 + i * 24;
        bool selected = i == app->sel;
        uint8_t color = selected ? C_WHITE : C_GRAY;
        if (selected) {
            canvas_rect(28, y - 4, CANVAS_W - 56, 22, C_DKBLUE);
            canvas_text(34, y, ">", 2, C_YELLOW);
        }
        if (i < SCORE_GAMES) {
            canvas_text(52, y, games[i]->name, 2, color);
            snprintf(buf, sizeof(buf), "%lu", (unsigned long)app->hi[i]);
            canvas_text_right(CANVAS_W - 34, y + 7, buf, 1, selected ? C_YELLOW : C_DKGRAY);
        }
        else {
            canvas_text(52, y, "CALIBRATE", 2, color);
        }
    }
    canvas_text_right(CANVAS_W - 34, 47, "BEST", 1, C_DKGRAY);

    canvas_rect(0, 186, CANVAS_W, 1, C_DKGRAY);
    if (pad->controller) {
        canvas_text_center(194, "TILT: CHOOSE    A: PLAY", 1, C_WHITE);
    }
    else {
        canvas_text_center(194, "TAP A BUTTON: CHOOSE    BOTH: PLAY", 1, C_WHITE);
    }
    snprintf(buf, sizeof(buf), "LEVELS %d %s", app->cfg->level_count,
             app->cfg->levels_from_sd ? "SD" : "BUILT IN");
    canvas_text(6, 226, buf, 1, C_DKGRAY);
    canvas_text_center(226, app->cfg->cfg_from_sd ? "CFG SD" : "CFG DEFAULT", 1, C_DKGRAY);
    draw_status(app, pad, CANVAS_W - 6, 226);
    if (!app->sd_ok) {
        canvas_text_center(210, "NO SD CARD: SCORES WILL NOT BE SAVED", 1, C_RED);
    }
}

void app_draw(const app_t* app, const pad_t* pad) {
    char buf[32];
    if (app->state == APP_MENU) {
        draw_menu(app, pad);
        return;
    }
    if (app->state == APP_CALIBRATE) {
        canvas_clear(C_BLACK);
        canvas_text_center(70, "CALIBRATE", 3, C_YELLOW);
        canvas_text_center(120, "HOLD THE CONTROLLER LEVEL", 1, C_WHITE);
        canvas_text_center(136, pad->controller ? "CENTRE SENT" : "NO CONTROLLER CONNECTED", 1,
                           pad->controller ? C_GREEN : C_RED);
        return;
    }

    canvas_clear(C_BLACK);
    games[app->game]->draw();
    draw_hud(app, pad);

    if (app->state == APP_PAUSE) {
        draw_box(200, 70);
        canvas_text_center(98, "PAUSED", 3, C_YELLOW);
        canvas_text_center(130, pad->controller ? "A: RESUME    HOME: MENU" : "BOTH: RESUME   HOLD BOTH: MENU",
                           1, C_WHITE);
    }
    else if (app->state == APP_LINK_LOST) {
        draw_box(230, 70);
        canvas_text_center(98, "CONTROLLER LOST", 2, C_RED);
        canvas_text_center(122, "RECONNECT TO CONTINUE", 1, C_WHITE);
        canvas_text_center(136, "ANY BASE BUTTON: MENU", 1, C_GRAY);
    }
    else if (app->state == APP_OVER) {
        draw_box(220, 96);
        canvas_text_center(88, app->won ? "YOU WIN!" : "GAME OVER", 3, app->won ? C_GREEN : C_RED);
        snprintf(buf, sizeof(buf), "%s %d", games[app->game]->score_label, app->last_score);
        canvas_text_center(120, buf, 2, C_WHITE);
        if (app->new_hi) {
            canvas_text_center(142, "NEW HIGH SCORE", 1, C_YELLOW);
        }
        if (app->timer == 0) {
            canvas_text_center(158, pad->controller ? "PRESS A" : "PRESS BOTH BUTTONS", 1, C_GRAY);
        }
    }
}
