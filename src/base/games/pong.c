// pong: you (left) against the computer (right), tilt left/right moves the paddle up/down
#include <string.h>

#include "game.h"

#define PADDLE_W 6
#define MARGIN   12
#define BALL     6
#define PLAYER_X MARGIN
#define AI_X     (CANVAS_W - MARGIN - PADDLE_W)
#define SERVE_TICKS 60

static struct {
    float player_y, ai_y, ball_x, ball_y, vx, vy;
    float start_speed, max_speed, ai_speed;
    int paddle_h, win_score;
    int player_score, ai_score, rally, best_rally;
    int serve_timer, serve_dir;
    uint32_t rng;
} g;

static void serve(int toward) {
    g.serve_timer = SERVE_TICKS;
    g.serve_dir = toward;
    g.rally = 0;
    g.ball_x = (CANVAS_W - BALL) / 2.0f;
    g.ball_y = PLAY_TOP + (PLAY_H - BALL) / 2.0f;
    g.vx = g.vy = 0;
}

static void pong_init(const config_t* cfg, uint32_t seed) {
    memset(&g, 0, sizeof(g));
    g.rng = seed | 1u;
    g.start_speed = 2.5f * cfg->ball_speed / 100.0f;
    g.max_speed = 6.5f * cfg->ball_speed / 100.0f;
    g.ai_speed = 2.3f * cfg->ai_skill / 100.0f;
    g.paddle_h = 40 * cfg->paddle_size / 100;
    g.win_score = cfg->pong_win;
    g.player_y = g.ai_y = PLAY_TOP + (PLAY_H - g.paddle_h) / 2.0f;
    serve(+1);
}

// reflects the ball off a paddle and speeds it up; returns true on a hit
static bool paddle_bounce(float px, float py, int toward) {
    bool overlap = g.ball_x < px + PADDLE_W && g.ball_x + BALL > px && g.ball_y < py + g.paddle_h &&
                   g.ball_y + BALL > py;
    bool heading = (toward < 0 && g.vx < 0) || (toward > 0 && g.vx > 0);
    if (!overlap || !heading) {
        return false;
    }
    float speed = absf(g.vx) + 0.22f;
    if (speed > g.max_speed) {
        speed = g.max_speed;
    }
    // where on the paddle it hit decides the angle: -1 (top edge) .. +1 (bottom edge)
    float offset = ((g.ball_y + BALL / 2.0f) - (py + g.paddle_h / 2.0f)) / (g.paddle_h / 2.0f);
    g.vy = clampf(offset, -1.0f, 1.0f) * 0.8f * speed;
    g.vx = (toward < 0 ? 1.0f : -1.0f) * speed;
    g.ball_x = toward < 0 ? px + PADDLE_W : px - BALL; // can't hit the same paddle twice
    return true;
}

static game_result_t pong_step(const ctl_t* ctl, uint32_t* sfx) {
    float lo = PLAY_TOP, hi = CANVAS_H - g.paddle_h;
    g.player_y = lo + (ctl->x + 1.0f) * 0.5f * (hi - lo);

    if (g.serve_timer > 0) {
        if (--g.serve_timer == 0) {
            float angle = (float)(rng_next(&g.rng) % 1000) / 1000.0f - 0.5f;
            g.vx = g.start_speed * (float)g.serve_dir;
            g.vy = g.start_speed * angle;
        }
        return GAME_RUNNING;
    }

    // the computer only chases when the ball is coming its way, so it can be beaten
    float target = g.vx > 0 ? g.ball_y + BALL / 2.0f - g.paddle_h / 2.0f
                            : PLAY_TOP + (PLAY_H - g.paddle_h) / 2.0f;
    if (absf(target - g.ai_y) > 5.0f) {
        g.ai_y += target > g.ai_y ? g.ai_speed : -g.ai_speed;
    }
    g.ai_y = clampf(g.ai_y, lo, hi);

    g.ball_x += g.vx;
    g.ball_y += g.vy;
    if (g.ball_y < PLAY_TOP) {
        g.ball_y = PLAY_TOP;
        g.vy = -g.vy;
        *sfx |= SFX_BIT(SFX_WALL);
    }
    else if (g.ball_y > CANVAS_H - BALL) {
        g.ball_y = CANVAS_H - BALL;
        g.vy = -g.vy;
        *sfx |= SFX_BIT(SFX_WALL);
    }

    if (paddle_bounce(PLAYER_X, g.player_y, -1)) {
        *sfx |= SFX_BIT(SFX_HIT);
        if (++g.rally > g.best_rally) {
            g.best_rally = g.rally;
        }
    }
    else if (paddle_bounce(AI_X, g.ai_y, +1)) {
        *sfx |= SFX_BIT(SFX_HIT);
    }

    if (g.ball_x + BALL < 0 || g.ball_x > CANVAS_W) {
        bool player_scored = g.ball_x > CANVAS_W;
        *sfx |= SFX_BIT(SFX_POINT);
        if (player_scored) {
            g.player_score++;
        }
        else {
            g.ai_score++;
        }
        if (g.player_score >= g.win_score) {
            return GAME_WON;
        }
        if (g.ai_score >= g.win_score) {
            return GAME_LOST;
        }
        serve(player_scored ? -1 : 1); // the loser of the point receives
    }
    return GAME_RUNNING;
}

static void pong_draw() {
    for (int y = PLAY_TOP + 3; y < CANVAS_H - 4; y += 14) {
        canvas_rect(CANVAS_W / 2 - 1, y, 2, 7, C_DKGRAY);
    }
    canvas_number(CANVAS_W / 2 - 40, PLAY_TOP + 6, g.player_score, 3, C_GRAY);
    canvas_number(CANVAS_W / 2 + 26, PLAY_TOP + 6, g.ai_score, 3, C_GRAY);
    canvas_rect(PLAYER_X, (int)g.player_y, PADDLE_W, g.paddle_h, C_WHITE);
    canvas_rect(AI_X, (int)g.ai_y, PADDLE_W, g.paddle_h, C_CYAN);
    canvas_rect((int)g.ball_x, (int)g.ball_y, BALL, BALL, C_YELLOW);
}

static int pong_score() {
    return g.best_rally;
}

const game_def_t pong_game = {"PONG", "RALLY", pong_init, pong_step, pong_draw, pong_score};
