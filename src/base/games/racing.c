// tilt racing: steer between slower cars, the road speeds up the further you get
#include <string.h>

#include "game.h"

#define ROAD_L   70
#define ROAD_W   180
#define LANES    4
#define LANE_W   (ROAD_W / LANES)
#define CAR_W    16
#define CAR_H    24
#define CAR_Y    (CANVAS_H - CAR_H - 8)
#define MAX_CARS 8
#define SAFE_TICKS 90 // no collisions for a moment after a crash

static struct {
    float car_x, dist, next_spawn, speed_scale;
    int lives, safe_timer;
    struct {
        bool active;
        float y;
        int lane;
        uint8_t color;
    } cars[MAX_CARS];
    int last_lane;
    uint32_t rng;
} g;

static float road_speed() {
    float s = 2.0f + g.dist / 1800.0f;
    return (s > 6.0f ? 6.0f : s) * g.speed_scale;
}

static void racing_init(const config_t* cfg, uint32_t seed) {
    memset(&g, 0, sizeof(g));
    g.rng = seed | 1u;
    g.lives = cfg->racing_lives;
    g.speed_scale = cfg->ball_speed / 100.0f;
    g.car_x = ROAD_L + (ROAD_W - CAR_W) / 2.0f;
    g.next_spawn = 60;
    g.last_lane = -1;
}

static void spawn_car() {
    static const uint8_t colors[] = {C_RED, C_YELLOW, C_CYAN, C_MAGENTA, C_ORANGE, C_WHITE};
    for (int i = 0; i < MAX_CARS; ++i) {
        if (g.cars[i].active) {
            continue;
        }
        int lane = (int)(rng_next(&g.rng) % LANES);
        if (lane == g.last_lane) { // never two in a row in one lane: always leaves a way through
            lane = (lane + 1 + (int)(rng_next(&g.rng) % (LANES - 1))) % LANES;
        }
        g.last_lane = lane;
        g.cars[i].active = true;
        g.cars[i].lane = lane;
        g.cars[i].y = PLAY_TOP - CAR_H;
        g.cars[i].color = colors[rng_next(&g.rng) % (sizeof(colors) / sizeof(colors[0]))];
        return;
    }
}

static game_result_t racing_step(const ctl_t* ctl, uint32_t* sfx) {
    g.car_x = ROAD_L + 2 + (ctl->x + 1.0f) * 0.5f * (ROAD_W - CAR_W - 4);
    float speed = road_speed();
    g.dist += speed;
    if (g.safe_timer > 0) {
        g.safe_timer--;
    }

    g.next_spawn -= speed;
    if (g.next_spawn <= 0) {
        spawn_car();
        g.next_spawn = 95.0f + (float)(rng_next(&g.rng) % 60); // room to change lanes
    }

    for (int i = 0; i < MAX_CARS; ++i) {
        if (!g.cars[i].active) {
            continue;
        }
        g.cars[i].y += speed * 0.7f; // traffic moves forward too, just slower than you
        if (g.cars[i].y > CANVAS_H) {
            g.cars[i].active = false;
            continue;
        }
        float x = ROAD_L + g.cars[i].lane * LANE_W + (LANE_W - CAR_W) / 2.0f;
        bool overlap = g.car_x < x + CAR_W && g.car_x + CAR_W > x && CAR_Y < g.cars[i].y + CAR_H &&
                       CAR_Y + CAR_H > g.cars[i].y;
        if (overlap && g.safe_timer == 0) {
            g.cars[i].active = false;
            *sfx |= SFX_BIT(SFX_CRASH);
            if (--g.lives <= 0) {
                return GAME_LOST;
            }
            g.safe_timer = SAFE_TICKS;
        }
    }
    return GAME_RUNNING;
}

static void draw_car(int x, int y, uint8_t color) {
    canvas_rect(x, y, CAR_W, CAR_H, color);
    canvas_rect(x + 2, y + 5, CAR_W - 4, 5, C_DKBLUE);  // windscreen
    canvas_rect(x + 2, y + 17, CAR_W - 4, 3, C_DKBLUE); // rear window
    canvas_rect(x - 1, y + 3, 2, 5, C_BLACK);           // wheels
    canvas_rect(x + CAR_W - 1, y + 3, 2, 5, C_BLACK);
    canvas_rect(x - 1, y + 16, 2, 5, C_BLACK);
    canvas_rect(x + CAR_W - 1, y + 16, 2, 5, C_BLACK);
}

static void racing_draw() {
    canvas_rect(0, PLAY_TOP, CANVAS_W, PLAY_H, C_DKGREEN);
    canvas_rect(ROAD_L, PLAY_TOP, ROAD_W, PLAY_H, C_DKGRAY);
    canvas_rect(ROAD_L - 3, PLAY_TOP, 3, PLAY_H, C_WHITE);
    canvas_rect(ROAD_L + ROAD_W, PLAY_TOP, 3, PLAY_H, C_WHITE);
    int scroll = (int)g.dist % 24;
    for (int lane = 1; lane < LANES; ++lane) {
        for (int y = PLAY_TOP - 24 + scroll; y < CANVAS_H; y += 24) {
            int top = y < PLAY_TOP ? PLAY_TOP : y;
            canvas_rect(ROAD_L + lane * LANE_W - 1, top, 2, y + 12 - top, C_GRAY);
        }
    }
    for (int i = 0; i < MAX_CARS; ++i) {
        if (g.cars[i].active && g.cars[i].y + CAR_H > PLAY_TOP) {
            int y = (int)g.cars[i].y;
            if (y >= PLAY_TOP) { // don't draw over the status bar while entering
                draw_car(ROAD_L + g.cars[i].lane * LANE_W + (LANE_W - CAR_W) / 2, y, g.cars[i].color);
            }
        }
    }
    if (g.safe_timer == 0 || (g.safe_timer / 6) % 2 == 0) { // blinks after a crash
        draw_car((int)g.car_x, CAR_Y, C_GREEN);
    }
    for (int i = 0; i < g.lives; ++i) {
        canvas_rect(6 + i * 9, PLAY_TOP + 5, 6, 6, C_RED);
    }
    canvas_text(CANVAS_W - 62, PLAY_TOP + 5, "KM/H", 1, C_WHITE);
    canvas_number(CANVAS_W - 34, PLAY_TOP + 5, (int)(road_speed() * 40), 1, C_WHITE);
}

static int racing_score() {
    return (int)(g.dist / 10.0f);
}

const game_def_t racing_game = {"TILT RACING", "DISTANCE", racing_init, racing_step, racing_draw,
                                racing_score};
