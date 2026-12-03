#include "app.h"

#include <stdio.h>

static const game_t* const games[SCORE_GAMES] = {&pong_game, &breakout_game, &racing_game,
                                                 &hockey_game};

#define RESULTS_LOCK_TICKS 60 // the results screen ignores buttons at first, so it isn't skipped
#define CALIBRATE_TICKS    120

static const game_t* current_game(const app_t* app) {
    return games[app->current_game];
}

void app_init(app_t* app, const config_t* config) {
    *app = (app_t){0};
    app->config = config;
    app->screen = SCREEN_MENU;
}

// changing screens

static void open_menu(app_t* app) {
    app->screen = SCREEN_MENU;
    app->menu_just_opened = true;
}

static void start_game(app_t* app, const pad_t* pad) {
    app->current_game = app->selected_item;
    app->controller_used = pad->controller_connected;
    app->new_high_score = false;
    uint32_t random_seed = app->tick_count * 2654435761u + 1u; // depends on when you pressed A
    current_game(app)->start(app->config, random_seed);
    app->screen = SCREEN_PLAYING;
    app->sounds_to_send |= SFX_BIT(SFX_START);
}

static void start_calibrating(app_t* app) {
    app->calibrate_requested = true;
    app->screen_timer = CALIBRATE_TICKS;
    app->screen = SCREEN_CALIBRATING;
    app->sounds_to_send |= SFX_BIT(SFX_SELECT);
}

static void pause_game(app_t* app) {
    app->screen = SCREEN_PAUSED;
    app->sounds_to_send |= SFX_BIT(SFX_SELECT);
}

static void record_high_score(app_t* app) {
    uint32_t* high_score = &app->high_scores[app->current_game];
    if (app->final_score > 0 && (uint32_t)app->final_score > *high_score) {
        *high_score = (uint32_t)app->final_score;
        app->new_high_score = true;
        app->high_scores_changed = true;
    }
}

static void finish_game(app_t* app, game_result_t result) {
    app->won = result == GAME_WON;
    app->final_score = current_game(app)->score();
    record_high_score(app);
    app->sounds_to_send |= SFX_BIT(app->won ? SFX_WIN : SFX_LOSE);
    app->screen_timer = RESULTS_LOCK_TICKS;
    app->screen = SCREEN_RESULTS;
}

// one tick of each screen

static void step_menu(app_t* app, const pad_t* pad) {
    if (pad->menu_next) {
        app->selected_item = (app->selected_item + 1) % MENU_ITEM_COUNT;
        app->sounds_to_send |= SFX_BIT(SFX_SELECT);
    }
    else if (pad->menu_previous) {
        app->selected_item = (app->selected_item + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;
        app->sounds_to_send |= SFX_BIT(SFX_SELECT);
    }

    if (pad->a_pressed) {
        if (app->selected_item == MENU_CALIBRATE_ITEM) {
            start_calibrating(app);
        }
        else {
            start_game(app, pad);
        }
    }
}

static void step_playing(app_t* app, const pad_t* pad) {
    if (pad->controller_connected) {
        app->controller_used = true;
    }
    else if (app->controller_used) { // the link dropped: freeze instead of losing the game
        app->screen = SCREEN_CONTROLLER_LOST;
        return;
    }

    if (pad->home_pressed) {
        pause_game(app);
        return;
    }

    game_input_t input = {
        .stick_x = pad->stick_x,
        .stick_y = pad->stick_y,
        .has_stick_y = pad->has_stick_y,
        .a_pressed = pad->a_pressed,
    };
    game_result_t result = current_game(app)->step(&input, &app->sounds_to_send);
    if (result != GAME_RUNNING) {
        finish_game(app, result);
    }
}

static void step_paused(app_t* app, const pad_t* pad) {
    if (pad->a_pressed) {
        app->screen = SCREEN_PLAYING;
    }
    else if (pad->home_pressed) {
        open_menu(app);
    }
}

static void step_controller_lost(app_t* app, const pad_t* pad) {
    if (pad->controller_connected) {
        app->screen = SCREEN_PAUSED; // let the player get ready before it carries on
        return;
    }
    bool any_base_button =
        pad->home_pressed || pad->a_pressed || pad->menu_previous || pad->menu_next;
    if (any_base_button) { // give up on the game
        open_menu(app);
    }
}

static void step_results(app_t* app, const pad_t* pad) {
    if (app->screen_timer > 0) {
        app->screen_timer--;
    }
    else if (pad->a_pressed || pad->home_pressed) {
        open_menu(app);
    }
}

static void step_calibrating(app_t* app) {
    app->screen_timer--;
    if (app->screen_timer <= 0) {
        open_menu(app);
    }
}

void app_step(app_t* app, const pad_t* pad) {
    app->tick_count++;

    switch (app->screen) {
    case SCREEN_MENU:
        step_menu(app, pad);
        break;
    case SCREEN_PLAYING:
        step_playing(app, pad);
        break;
    case SCREEN_PAUSED:
        step_paused(app, pad);
        break;
    case SCREEN_CONTROLLER_LOST:
        step_controller_lost(app, pad);
        break;
    case SCREEN_RESULTS:
        step_results(app, pad);
        break;
    case SCREEN_CALIBRATING:
        step_calibrating(app);
        break;
    }
}

// drawing

static void draw_message_box(int width, int height) {
    int x = (CANVAS_WIDTH - width) / 2;
    int y = (CANVAS_HEIGHT - height) / 2 + 8;
    canvas_rect(x, y, width, height, COLOR_BLACK);
    canvas_outline(x, y, width, height, COLOR_WHITE);
}

// "SD" and "PAD"/"BTN" in the corner: green when the card / controller is there
static void draw_connection_status(const app_t* app, const pad_t* pad, int right_x, int y) {
    bool controller = pad->controller_connected;
    canvas_text_right_aligned(right_x, y, controller ? "PAD" : "BTN", 1,
                              controller ? COLOR_GREEN : COLOR_GRAY);
    canvas_text_right_aligned(right_x - 24, y, "SD", 1, app->sd_card_ok ? COLOR_GREEN : COLOR_RED);
}

static void draw_menu_item(const app_t* app, int item) {
    int y = 56 + item * 24;
    bool selected = item == app->selected_item;
    if (selected) {
        canvas_rect(28, y - 4, CANVAS_WIDTH - 56, 22, COLOR_DARK_BLUE);
        canvas_text(34, y, ">", 2, COLOR_YELLOW);
    }

    uint8_t name_color = selected ? COLOR_WHITE : COLOR_GRAY;
    if (item == MENU_CALIBRATE_ITEM) {
        canvas_text(52, y, "CALIBRATE", 2, name_color);
        return;
    }
    char high_score[16];
    snprintf(high_score, sizeof(high_score), "%lu", (unsigned long)app->high_scores[item]);
    canvas_text(52, y, games[item]->name, 2, name_color);
    canvas_text_right_aligned(CANVAS_WIDTH - 34, y + 7, high_score, 1,
                              selected ? COLOR_YELLOW : COLOR_DARK_GRAY);
}

// where the settings and levels came from, so you can see the SD card was read
static void draw_menu_footer(const app_t* app, const pad_t* pad) {
    const config_t* config = app->config;
    char levels[24];
    snprintf(levels, sizeof(levels), "LEVELS %d %s", config->level_count,
             config->levels_from_card ? "SD" : "BUILT IN");

    canvas_text(6, 226, levels, 1, COLOR_DARK_GRAY);
    canvas_text_centered(226, config->settings_from_card ? "CFG SD" : "CFG DEFAULT", 1,
                         COLOR_DARK_GRAY);
    draw_connection_status(app, pad, CANVAS_WIDTH - 6, 226);
    if (!app->sd_card_ok) {
        canvas_text_centered(210, "NO SD CARD: SCORES WILL NOT BE SAVED", 1, COLOR_RED);
    }
}

static void draw_menu(const app_t* app, const pad_t* pad) {
    canvas_clear(COLOR_BLACK);
    canvas_text_centered(10, "WIIRAJ", 4, COLOR_YELLOW);
    canvas_rect(40, 44, CANVAS_WIDTH - 80, 1, COLOR_DARK_GRAY);

    for (int item = 0; item < MENU_ITEM_COUNT; ++item) {
        draw_menu_item(app, item);
    }
    canvas_text_right_aligned(CANVAS_WIDTH - 34, 47, "BEST", 1, COLOR_DARK_GRAY);

    canvas_rect(0, 186, CANVAS_WIDTH, 1, COLOR_DARK_GRAY);
    const char* controls = pad->controller_connected ? "TILT: CHOOSE    A: PLAY"
                                                     : "TAP A BUTTON: CHOOSE    BOTH: PLAY";
    canvas_text_centered(194, controls, 1, COLOR_WHITE);
    draw_menu_footer(app, pad);
}

static void draw_calibrating(const pad_t* pad) {
    canvas_clear(COLOR_BLACK);
    canvas_text_centered(70, "CALIBRATE", 3, COLOR_YELLOW);
    canvas_text_centered(120, "HOLD THE CONTROLLER LEVEL", 1, COLOR_WHITE);
    if (pad->controller_connected) {
        canvas_text_centered(136, "CENTRE SENT", 1, COLOR_GREEN);
    }
    else {
        canvas_text_centered(136, "NO CONTROLLER CONNECTED", 1, COLOR_RED);
    }
}

// the bar along the top while playing: game, score, high score and connections
static void draw_status_bar(const app_t* app, const pad_t* pad) {
    const game_t* game = current_game(app);
    char score[24], high_score[24];
    snprintf(score, sizeof(score), "%s %d", game->score_label, game->score());
    snprintf(high_score, sizeof(high_score), "HI %lu",
             (unsigned long)app->high_scores[app->current_game]);

    canvas_rect(0, 0, CANVAS_WIDTH, HUD_HEIGHT - 1, COLOR_BLACK);
    canvas_rect(0, HUD_HEIGHT - 1, CANVAS_WIDTH, 1, COLOR_DARK_GRAY);
    canvas_text(4, 4, game->name, 1, COLOR_YELLOW);
    canvas_text_centered(4, score, 1, COLOR_WHITE);
    canvas_text_right_aligned(CANVAS_WIDTH - 50, 4, high_score, 1, COLOR_GRAY);
    draw_connection_status(app, pad, CANVAS_WIDTH - 4, 4);
}

static void draw_paused(const pad_t* pad) {
    const char* controls =
        pad->controller_connected ? "A: RESUME    HOME: MENU" : "BOTH: RESUME   HOLD BOTH: MENU";
    draw_message_box(200, 70);
    canvas_text_centered(98, "PAUSED", 3, COLOR_YELLOW);
    canvas_text_centered(130, controls, 1, COLOR_WHITE);
}

static void draw_controller_lost() {
    draw_message_box(230, 70);
    canvas_text_centered(98, "CONTROLLER LOST", 2, COLOR_RED);
    canvas_text_centered(122, "RECONNECT TO CONTINUE", 1, COLOR_WHITE);
    canvas_text_centered(136, "ANY BASE BUTTON: MENU", 1, COLOR_GRAY);
}

static void draw_results(const app_t* app, const pad_t* pad) {
    char score[32];
    snprintf(score, sizeof(score), "%s %d", current_game(app)->score_label, app->final_score);

    draw_message_box(220, 96);
    if (app->won) {
        canvas_text_centered(88, "YOU WIN!", 3, COLOR_GREEN);
    }
    else {
        canvas_text_centered(88, "GAME OVER", 3, COLOR_RED);
    }
    canvas_text_centered(120, score, 2, COLOR_WHITE);
    if (app->new_high_score) {
        canvas_text_centered(142, "NEW HIGH SCORE", 1, COLOR_YELLOW);
    }
    if (app->screen_timer == 0) { // buttons work again
        const char* hint = pad->controller_connected ? "PRESS A" : "PRESS BOTH BUTTONS";
        canvas_text_centered(158, hint, 1, COLOR_GRAY);
    }
}

void app_draw(const app_t* app, const pad_t* pad) {
    if (app->screen == SCREEN_MENU) {
        draw_menu(app, pad);
        return;
    }
    if (app->screen == SCREEN_CALIBRATING) {
        draw_calibrating(pad);
        return;
    }

    // a game screen, maybe with a message on top
    canvas_clear(COLOR_BLACK);
    current_game(app)->draw();
    draw_status_bar(app, pad);

    if (app->screen == SCREEN_PAUSED) {
        draw_paused(pad);
    }
    else if (app->screen == SCREEN_CONTROLLER_LOST) {
        draw_controller_lost();
    }
    else if (app->screen == SCREEN_RESULTS) {
        draw_results(app, pad);
    }
}
