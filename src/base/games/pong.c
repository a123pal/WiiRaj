// pong: you (left paddle) against the computer (right paddle).
// tilting left/right moves your paddle up/down
#include <string.h>

#include "game.h"

#define PADDLE_WIDTH      6
#define SIDE_MARGIN       12
#define PLAYER_PADDLE_X   SIDE_MARGIN
#define CPU_PADDLE_X      (CANVAS_WIDTH - SIDE_MARGIN - PADDLE_WIDTH)
#define BALL_SIZE         6
#define SERVE_DELAY_TICKS 60
#define SPEEDUP_PER_HIT   0.22f
#define MAX_BOUNCE_SLOPE  0.8f // vertical speed off the very edge of a paddle, relative to total
#define CPU_DEAD_ZONE     5.0f // the computer stops chasing when this close to its target

static struct {
    float player_y, cpu_y; // top edge of each paddle
    float ball_x, ball_y;  // top left corner of the ball
    float ball_vx, ball_vy;
    float serve_speed, max_speed, cpu_speed;
    int paddle_height;
    int points_to_win, player_points, cpu_points;
    int rally, best_rally; // player hits in a row, the score
    int serve_timer;       // ticks until the ball moves
    int serve_direction;   // -1 = toward the player, +1 = toward the computer
    uint32_t random_state;
} pong;

static float paddle_lowest_y() {
    return CANVAS_HEIGHT - pong.paddle_height;
}

static float paddle_centered_y() {
    return PLAY_TOP + (PLAY_HEIGHT - pong.paddle_height) / 2.0f;
}

// puts the ball in the middle; it starts moving after a short delay
static void serve(int direction) {
    pong.serve_timer = SERVE_DELAY_TICKS;
    pong.serve_direction = direction;
    pong.rally = 0;
    pong.ball_x = (CANVAS_WIDTH - BALL_SIZE) / 2.0f;
    pong.ball_y = PLAY_TOP + (PLAY_HEIGHT - BALL_SIZE) / 2.0f;
    pong.ball_vx = 0;
    pong.ball_vy = 0;
}

static void launch_ball() {
    float slope = (float)random_below(&pong.random_state, 1000) / 1000.0f - 0.5f; // -0.5..0.5
    pong.ball_vx = pong.serve_speed * (float)pong.serve_direction;
    pong.ball_vy = pong.serve_speed * slope;
}

static void pong_start(const config_t* config, uint32_t random_seed) {
    memset(&pong, 0, sizeof(pong));
    pong.random_state = random_seed | 1u;
    pong.serve_speed = 2.5f * config->ball_speed / 100.0f;
    pong.max_speed = 6.5f * config->ball_speed / 100.0f;
    pong.cpu_speed = 2.3f * config->ai_skill / 100.0f;
    pong.paddle_height = 40 * config->paddle_size / 100;
    pong.points_to_win = config->pong_win;
    pong.player_y = paddle_centered_y();
    pong.cpu_y = pong.player_y;
    serve(+1);
}

// the computer only chases the ball when it's coming its way, so it can be beaten
static void move_cpu_paddle() {
    float target_y = paddle_centered_y();
    if (pong.ball_vx > 0) {
        target_y = pong.ball_y + BALL_SIZE / 2.0f - pong.paddle_height / 2.0f;
    }
    if (absf(target_y - pong.cpu_y) > CPU_DEAD_ZONE) {
        pong.cpu_y += target_y > pong.cpu_y ? pong.cpu_speed : -pong.cpu_speed;
    }
    pong.cpu_y = clampf(pong.cpu_y, PLAY_TOP, paddle_lowest_y());
}

static void move_ball(uint32_t* sounds) {
    pong.ball_x += pong.ball_vx;
    pong.ball_y += pong.ball_vy;

    float lowest_ball_y = CANVAS_HEIGHT - BALL_SIZE;
    if (pong.ball_y < PLAY_TOP) {
        pong.ball_y = PLAY_TOP;
        pong.ball_vy = -pong.ball_vy;
        *sounds |= SFX_BIT(SFX_WALL);
    }
    else if (pong.ball_y > lowest_ball_y) {
        pong.ball_y = lowest_ball_y;
        pong.ball_vy = -pong.ball_vy;
        *sounds |= SFX_BIT(SFX_WALL);
    }
}

// sends the ball back if it's touching the paddle and heading toward it, a little faster each
// time. where it hits the paddle sets the angle. returns true on a hit
static bool bounce_off_paddle(float paddle_x, float paddle_y, int paddle_side) {
    bool touching = boxes_overlap(pong.ball_x, pong.ball_y, BALL_SIZE, BALL_SIZE, paddle_x,
                                  paddle_y, PADDLE_WIDTH, pong.paddle_height);
    bool heading_toward_paddle =
        (paddle_side < 0 && pong.ball_vx < 0) || (paddle_side > 0 && pong.ball_vx > 0);
    if (!touching || !heading_toward_paddle) {
        return false;
    }

    float speed = absf(pong.ball_vx) + SPEEDUP_PER_HIT;
    if (speed > pong.max_speed) {
        speed = pong.max_speed;
    }

    // -1 at the top edge of the paddle, +1 at the bottom edge
    float half_paddle = pong.paddle_height / 2.0f;
    float ball_center_y = pong.ball_y + BALL_SIZE / 2.0f;
    float hit_position = (ball_center_y - (paddle_y + half_paddle)) / half_paddle;

    pong.ball_vy = clampf(hit_position, -1.0f, 1.0f) * MAX_BOUNCE_SLOPE * speed;
    pong.ball_vx = paddle_side < 0 ? speed : -speed;
    // move it clear of the paddle so it can't be hit twice
    pong.ball_x = paddle_side < 0 ? paddle_x + PADDLE_WIDTH : paddle_x - BALL_SIZE;
    return true;
}

static void bounce_off_paddles(uint32_t* sounds) {
    if (bounce_off_paddle(PLAYER_PADDLE_X, pong.player_y, -1)) {
        *sounds |= SFX_BIT(SFX_HIT);
        pong.rally++;
        if (pong.rally > pong.best_rally) {
            pong.best_rally = pong.rally;
        }
    }
    else if (bounce_off_paddle(CPU_PADDLE_X, pong.cpu_y, +1)) {
        *sounds |= SFX_BIT(SFX_HIT);
    }
}

static game_result_t check_for_point(uint32_t* sounds) {
    bool past_cpu = pong.ball_x > CANVAS_WIDTH;
    bool past_player = pong.ball_x + BALL_SIZE < 0;
    if (!past_cpu && !past_player) {
        return GAME_RUNNING;
    }

    *sounds |= SFX_BIT(SFX_POINT);
    if (past_cpu) {
        pong.player_points++;
    }
    else {
        pong.cpu_points++;
    }

    if (pong.player_points >= pong.points_to_win) {
        return GAME_WON;
    }
    if (pong.cpu_points >= pong.points_to_win) {
        return GAME_LOST;
    }
    serve(past_cpu ? -1 : +1); // whoever lost the point receives the serve
    return GAME_RUNNING;
}

static game_result_t pong_step(const game_input_t* input, uint32_t* sounds) {
    pong.player_y = stick_to_range(input->stick_x, PLAY_TOP, paddle_lowest_y());

    if (pong.serve_timer > 0) {
        pong.serve_timer--;
        if (pong.serve_timer == 0) {
            launch_ball();
        }
        return GAME_RUNNING;
    }

    move_cpu_paddle();
    move_ball(sounds);
    bounce_off_paddles(sounds);
    return check_for_point(sounds);
}

static void draw_center_line() {
    for (int y = PLAY_TOP + 3; y < CANVAS_HEIGHT - 4; y += 14) {
        canvas_rect(CANVAS_WIDTH / 2 - 1, y, 2, 7, COLOR_DARK_GRAY);
    }
}

static void pong_draw() {
    draw_center_line();
    canvas_number(CANVAS_WIDTH / 2 - 40, PLAY_TOP + 6, pong.player_points, 3, COLOR_GRAY);
    canvas_number(CANVAS_WIDTH / 2 + 26, PLAY_TOP + 6, pong.cpu_points, 3, COLOR_GRAY);
    canvas_rect(PLAYER_PADDLE_X, (int)pong.player_y, PADDLE_WIDTH, pong.paddle_height, COLOR_WHITE);
    canvas_rect(CPU_PADDLE_X, (int)pong.cpu_y, PADDLE_WIDTH, pong.paddle_height, COLOR_CYAN);
    canvas_rect((int)pong.ball_x, (int)pong.ball_y, BALL_SIZE, BALL_SIZE, COLOR_YELLOW);
}

static int pong_score() {
    return pong.best_rally;
}

const game_t pong_game = {
    .name = "PONG",
    .score_label = "RALLY",
    .start = pong_start,
    .step = pong_step,
    .draw = pong_draw,
    .score = pong_score,
};
