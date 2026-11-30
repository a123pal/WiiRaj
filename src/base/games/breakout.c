// breakout: levels come from LEVELS.TXT on the SD card (or the built-in ones)
#include <math.h>
#include <string.h>

#include "game.h"

#define BRICK_W   30
#define BRICK_H   8
#define BRICK_DX  32 // column pitch: 10 columns fill the 320 px width
#define BRICK_DY  10
#define BRICK_X0  1
#define BRICK_Y0  (PLAY_TOP + 14)
#define PADDLE_H  5
#define PADDLE_Y  (CANVAS_H - 12)
#define BALL      5
#define AUTO_LAUNCH_TICKS 120

static struct {
    const config_t* cfg;
    uint8_t bricks[LEVEL_ROWS][LEVEL_COLS];
    int bricks_left;
    float paddle_x, ball_x, ball_y, vx, vy, speed;
    int paddle_w, lives, score, level;
    bool stuck; // ball is resting on the paddle
    int stuck_timer;
    uint32_t rng;
} g;

static void load_level() {
    memcpy(g.bricks, g.cfg->levels[g.level % g.cfg->level_count], sizeof(g.bricks));
    g.bricks_left = 0;
    for (int r = 0; r < LEVEL_ROWS; ++r) {
        for (int c = 0; c < LEVEL_COLS; ++c) {
            g.bricks_left += g.bricks[r][c] != 0;
        }
    }
    g.stuck = true;
    g.stuck_timer = AUTO_LAUNCH_TICKS;
}

static void breakout_init(const config_t* cfg, uint32_t seed) {
    memset(&g, 0, sizeof(g));
    g.cfg = cfg;
    g.rng = seed | 1u;
    g.paddle_w = 48 * cfg->paddle_size / 100;
    g.lives = cfg->breakout_lives;
    g.speed = 2.6f * cfg->ball_speed / 100.0f;
    g.paddle_x = (CANVAS_W - g.paddle_w) / 2.0f;
    load_level();
}

// hits the brick under the point, if any; returns true if there was one
static bool hit_brick_at(float px, float py, uint32_t* sfx) {
    int col = ((int)px - BRICK_X0) / BRICK_DX;
    int row = ((int)py - BRICK_Y0) / BRICK_DY;
    if (px < BRICK_X0 || py < BRICK_Y0 || col >= LEVEL_COLS || row >= LEVEL_ROWS) {
        return false;
    }
    // the 2 px gaps between bricks are empty
    if (((int)px - BRICK_X0) % BRICK_DX >= BRICK_W || ((int)py - BRICK_Y0) % BRICK_DY >= BRICK_H) {
        return false;
    }
    uint8_t* brick = &g.bricks[row][col];
    if (*brick == 0) {
        return false;
    }
    if (*brick == 8) {
        *brick = 9; // hard brick: cracked, needs one more hit
        *sfx |= SFX_BIT(SFX_WALL);
    }
    else {
        g.score += *brick == 9 ? 30 : 10;
        *brick = 0;
        g.bricks_left--;
        *sfx |= SFX_BIT(SFX_BRICK);
    }
    return true;
}

static bool hit_bricks(uint32_t* sfx) {
    // test the centre first so one brick is hit per move, then the corners
    return hit_brick_at(g.ball_x + BALL / 2.0f, g.ball_y + BALL / 2.0f, sfx) ||
           hit_brick_at(g.ball_x, g.ball_y, sfx) || hit_brick_at(g.ball_x + BALL - 1, g.ball_y, sfx) ||
           hit_brick_at(g.ball_x, g.ball_y + BALL - 1, sfx) ||
           hit_brick_at(g.ball_x + BALL - 1, g.ball_y + BALL - 1, sfx);
}

static game_result_t breakout_step(const ctl_t* ctl, uint32_t* sfx) {
    g.paddle_x = (ctl->x + 1.0f) * 0.5f * (CANVAS_W - g.paddle_w);

    if (g.stuck) {
        g.ball_x = g.paddle_x + (g.paddle_w - BALL) / 2.0f;
        g.ball_y = PADDLE_Y - BALL;
        if (ctl->a || --g.stuck_timer <= 0) {
            float angle = (float)(rng_next(&g.rng) % 1000) / 1000.0f - 0.5f; // -0.5..0.5
            g.vx = g.speed * angle;
            g.vy = -g.speed;
            g.stuck = false;
            *sfx |= SFX_BIT(SFX_HIT);
        }
        return GAME_RUNNING;
    }

    // move one axis at a time so we know which way to bounce
    g.ball_x += g.vx;
    if (g.ball_x < 0) {
        g.ball_x = 0;
        g.vx = -g.vx;
        *sfx |= SFX_BIT(SFX_WALL);
    }
    else if (g.ball_x > CANVAS_W - BALL) {
        g.ball_x = CANVAS_W - BALL;
        g.vx = -g.vx;
        *sfx |= SFX_BIT(SFX_WALL);
    }
    else if (hit_bricks(sfx)) {
        g.ball_x -= g.vx;
        g.vx = -g.vx;
    }

    g.ball_y += g.vy;
    if (g.ball_y < PLAY_TOP) {
        g.ball_y = PLAY_TOP;
        g.vy = -g.vy;
        *sfx |= SFX_BIT(SFX_WALL);
    }
    else if (hit_bricks(sfx)) {
        g.ball_y -= g.vy;
        g.vy = -g.vy;
    }

    // paddle: the hit position sets the angle, total speed stays the same
    if (g.vy > 0 && g.ball_y + BALL >= PADDLE_Y && g.ball_y < PADDLE_Y + PADDLE_H &&
        g.ball_x + BALL > g.paddle_x && g.ball_x < g.paddle_x + g.paddle_w) {
        float offset = ((g.ball_x + BALL / 2.0f) - (g.paddle_x + g.paddle_w / 2.0f)) / (g.paddle_w / 2.0f);
        offset = clampf(offset, -0.85f, 0.85f);
        float total = g.speed * 1.12f;
        g.vx = offset * total;
        g.vy = -sqrtf(total * total - g.vx * g.vx);
        g.ball_y = PADDLE_Y - BALL;
        *sfx |= SFX_BIT(SFX_HIT);
    }

    if (g.ball_y > CANVAS_H) { // missed
        *sfx |= SFX_BIT(SFX_CRASH);
        if (--g.lives <= 0) {
            return GAME_LOST;
        }
        g.stuck = true;
        g.stuck_timer = AUTO_LAUNCH_TICKS;
    }

    if (g.bricks_left == 0) {
        *sfx |= SFX_BIT(SFX_POINT);
        g.score += 100;
        if (++g.level >= g.cfg->level_count) {
            return GAME_WON;
        }
        g.speed *= 1.08f;
        load_level();
    }
    return GAME_RUNNING;
}

static void breakout_draw() {
    static const uint8_t colors[] = {0, C_RED, C_ORANGE, C_YELLOW, C_GREEN, C_CYAN, C_BLUE, C_MAGENTA};
    for (int r = 0; r < LEVEL_ROWS; ++r) {
        for (int c = 0; c < LEVEL_COLS; ++c) {
            uint8_t b = g.bricks[r][c];
            if (b == 0) {
                continue;
            }
            int x = BRICK_X0 + c * BRICK_DX, y = BRICK_Y0 + r * BRICK_DY;
            canvas_rect(x, y, BRICK_W, BRICK_H, b >= 8 ? C_GRAY : colors[b]);
            if (b == 8) {
                canvas_frame(x, y, BRICK_W, BRICK_H, C_WHITE);
            }
            else if (b == 9) { // cracked
                canvas_rect(x + BRICK_W / 2 - 1, y, 2, BRICK_H, C_BLACK);
            }
        }
    }
    canvas_rect((int)g.paddle_x, PADDLE_Y, g.paddle_w, PADDLE_H, C_WHITE);
    canvas_rect((int)g.ball_x, (int)g.ball_y, BALL, BALL, C_YELLOW);
    canvas_text(2, PLAY_TOP + 3, "LEVEL", 1, C_GRAY);
    canvas_number(36, PLAY_TOP + 3, g.level + 1, 1, C_GRAY);
    for (int i = 0; i < g.lives; ++i) {
        canvas_rect(CANVAS_W - 8 - i * 8, PLAY_TOP + 3, 5, 5, C_RED);
    }
    if (g.stuck) {
        canvas_text_center(150, "PRESS A TO LAUNCH", 1, C_GRAY);
    }
}

static int breakout_score() {
    return g.score;
}

const game_def_t breakout_game = {"BREAKOUT", "POINTS", breakout_init, breakout_step,
                                  breakout_draw, breakout_score};
