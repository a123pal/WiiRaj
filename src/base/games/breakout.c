// breakout: the levels come from LEVELS.TXT on the SD card (or the built-in ones)
#include <math.h>
#include <string.h>

#include "game.h"

#define BRICK_WIDTH       30
#define BRICK_HEIGHT      8
#define BRICK_SPACING_X   32 // 10 columns fill the 320 px width, with 2 px gaps
#define BRICK_SPACING_Y   10
#define BRICKS_LEFT       1
#define BRICKS_TOP        (PLAY_TOP + 14)
#define PADDLE_HEIGHT     5
#define PADDLE_Y          (CANVAS_HEIGHT - 12)
#define BALL_SIZE         5
#define AUTO_LAUNCH_TICKS 120
#define MAX_BOUNCE_SLOPE  0.85f // sideways speed off the very edge of the paddle, relative to total
#define PADDLE_SPEEDUP    1.12f // the ball leaves the paddle this much faster than it was served
#define LEVEL_SPEEDUP     1.08f
#define POINTS_PER_BRICK  10
#define POINTS_PER_HARD_BRICK 30
#define POINTS_PER_LEVEL      100

static struct {
    const config_t* config;
    uint8_t bricks[LEVEL_ROWS][LEVEL_COLUMNS]; // BRICK_ values
    int bricks_left;
    int level; // index into config->levels
    float paddle_x;
    int paddle_width;
    float ball_x, ball_y; // top left corner of the ball
    float ball_vx, ball_vy;
    float serve_speed;
    bool ball_on_paddle;   // waiting to be launched
    int auto_launch_timer; // ticks until it launches by itself
    int lives, score;
    uint32_t random_state;
} breakout;

static void hold_ball_on_paddle() {
    breakout.ball_on_paddle = true;
    breakout.auto_launch_timer = AUTO_LAUNCH_TICKS;
}

static void load_level() {
    const config_t* config = breakout.config;
    memcpy(breakout.bricks, config->levels[breakout.level % config->level_count],
           sizeof(breakout.bricks));

    breakout.bricks_left = 0;
    for (int row = 0; row < LEVEL_ROWS; ++row) {
        for (int column = 0; column < LEVEL_COLUMNS; ++column) {
            if (breakout.bricks[row][column] != BRICK_NONE) {
                breakout.bricks_left++;
            }
        }
    }
    hold_ball_on_paddle();
}

static void breakout_start(const config_t* config, uint32_t random_seed) {
    memset(&breakout, 0, sizeof(breakout));
    breakout.config = config;
    breakout.random_state = random_seed | 1u;
    breakout.paddle_width = 48 * config->paddle_size / 100;
    breakout.lives = config->breakout_lives;
    breakout.serve_speed = 2.6f * config->ball_speed / 100.0f;
    breakout.paddle_x = (CANVAS_WIDTH - breakout.paddle_width) / 2.0f;
    load_level();
}

static void launch_ball(uint32_t* sounds) {
    float slope = (float)random_below(&breakout.random_state, 1000) / 1000.0f - 0.5f; // -0.5..0.5
    breakout.ball_vx = breakout.serve_speed * slope;
    breakout.ball_vy = -breakout.serve_speed;
    breakout.ball_on_paddle = false;
    *sounds |= SFX_BIT(SFX_HIT);
}

// the brick under a point, or NULL if the point is in a gap, an empty square or outside the wall
static uint8_t* brick_at(float x, float y) {
    if (x < BRICKS_LEFT || y < BRICKS_TOP) {
        return NULL;
    }
    int offset_x = (int)x - BRICKS_LEFT;
    int offset_y = (int)y - BRICKS_TOP;
    int column = offset_x / BRICK_SPACING_X;
    int row = offset_y / BRICK_SPACING_Y;
    if (column >= LEVEL_COLUMNS || row >= LEVEL_ROWS) {
        return NULL;
    }
    bool in_gap =
        offset_x % BRICK_SPACING_X >= BRICK_WIDTH || offset_y % BRICK_SPACING_Y >= BRICK_HEIGHT;
    if (in_gap || breakout.bricks[row][column] == BRICK_NONE) {
        return NULL;
    }
    return &breakout.bricks[row][column];
}

static void hit_brick(uint8_t* brick, uint32_t* sounds) {
    if (*brick == BRICK_HARD) {
        *brick = BRICK_CRACKED;
        *sounds |= SFX_BIT(SFX_WALL);
        return;
    }
    breakout.score += *brick == BRICK_CRACKED ? POINTS_PER_HARD_BRICK : POINTS_PER_BRICK;
    *brick = BRICK_NONE;
    breakout.bricks_left--;
    *sounds |= SFX_BIT(SFX_BRICK);
}

// hits at most one brick touching the ball. returns true if it did
static bool hit_a_brick(uint32_t* sounds) {
    float left = breakout.ball_x, right = breakout.ball_x + BALL_SIZE - 1;
    float top = breakout.ball_y, bottom = breakout.ball_y + BALL_SIZE - 1;
    // the centre first, then the corners
    float points[][2] = {
        {breakout.ball_x + BALL_SIZE / 2.0f, breakout.ball_y + BALL_SIZE / 2.0f},
        {left, top},
        {right, top},
        {left, bottom},
        {right, bottom},
    };
    for (int i = 0; i < 5; ++i) {
        uint8_t* brick = brick_at(points[i][0], points[i][1]);
        if (brick) {
            hit_brick(brick, sounds);
            return true;
        }
    }
    return false;
}

// moves the ball one axis at a time, so a bounce knows which direction to reverse
static void move_ball_sideways(uint32_t* sounds) {
    float rightmost_x = CANVAS_WIDTH - BALL_SIZE;
    breakout.ball_x += breakout.ball_vx;
    if (breakout.ball_x < 0) {
        breakout.ball_x = 0;
        breakout.ball_vx = -breakout.ball_vx;
        *sounds |= SFX_BIT(SFX_WALL);
    }
    else if (breakout.ball_x > rightmost_x) {
        breakout.ball_x = rightmost_x;
        breakout.ball_vx = -breakout.ball_vx;
        *sounds |= SFX_BIT(SFX_WALL);
    }
    else if (hit_a_brick(sounds)) {
        breakout.ball_x -= breakout.ball_vx;
        breakout.ball_vx = -breakout.ball_vx;
    }
}

static void move_ball_vertically(uint32_t* sounds) {
    breakout.ball_y += breakout.ball_vy;
    if (breakout.ball_y < PLAY_TOP) {
        breakout.ball_y = PLAY_TOP;
        breakout.ball_vy = -breakout.ball_vy;
        *sounds |= SFX_BIT(SFX_WALL);
    }
    else if (hit_a_brick(sounds)) {
        breakout.ball_y -= breakout.ball_vy;
        breakout.ball_vy = -breakout.ball_vy;
    }
}

// where the ball lands on the paddle sets its angle, and its total speed stays the same
static void bounce_off_paddle(uint32_t* sounds) {
    bool falling = breakout.ball_vy > 0;
    bool level_with_paddle =
        breakout.ball_y + BALL_SIZE >= PADDLE_Y && breakout.ball_y < PADDLE_Y + PADDLE_HEIGHT;
    bool above_paddle = breakout.ball_x + BALL_SIZE > breakout.paddle_x &&
                        breakout.ball_x < breakout.paddle_x + breakout.paddle_width;
    if (!falling || !level_with_paddle || !above_paddle) {
        return;
    }

    // -1 at the left edge of the paddle, +1 at the right edge
    float half_paddle = breakout.paddle_width / 2.0f;
    float ball_center_x = breakout.ball_x + BALL_SIZE / 2.0f;
    float hit_position = (ball_center_x - (breakout.paddle_x + half_paddle)) / half_paddle;
    hit_position = clampf(hit_position, -MAX_BOUNCE_SLOPE, MAX_BOUNCE_SLOPE);

    float speed = breakout.serve_speed * PADDLE_SPEEDUP;
    breakout.ball_vx = hit_position * speed;
    breakout.ball_vy = -sqrtf(speed * speed - breakout.ball_vx * breakout.ball_vx);
    breakout.ball_y = PADDLE_Y - BALL_SIZE;
    *sounds |= SFX_BIT(SFX_HIT);
}

static game_result_t breakout_step(const game_input_t* input, uint32_t* sounds) {
    breakout.paddle_x = stick_to_range(input->stick_x, 0, CANVAS_WIDTH - breakout.paddle_width);

    if (breakout.ball_on_paddle) {
        breakout.ball_x = breakout.paddle_x + (breakout.paddle_width - BALL_SIZE) / 2.0f;
        breakout.ball_y = PADDLE_Y - BALL_SIZE;
        // A launches it, otherwise it goes by itself when the timer runs out
        if (input->a_pressed || --breakout.auto_launch_timer <= 0) {
            launch_ball(sounds);
        }
        return GAME_RUNNING;
    }

    move_ball_sideways(sounds);
    move_ball_vertically(sounds);
    bounce_off_paddle(sounds);

    bool ball_lost = breakout.ball_y > CANVAS_HEIGHT;
    if (ball_lost) {
        *sounds |= SFX_BIT(SFX_CRASH);
        breakout.lives--;
        if (breakout.lives <= 0) {
            return GAME_LOST;
        }
        hold_ball_on_paddle();
    }

    if (breakout.bricks_left == 0) {
        *sounds |= SFX_BIT(SFX_POINT);
        breakout.score += POINTS_PER_LEVEL;
        breakout.level++;
        if (breakout.level >= breakout.config->level_count) {
            return GAME_WON;
        }
        breakout.serve_speed *= LEVEL_SPEEDUP;
        load_level();
    }
    return GAME_RUNNING;
}

static void draw_brick(int x, int y, uint8_t brick) {
    static const uint8_t colors[] = {
        COLOR_BLACK, COLOR_RED,  COLOR_ORANGE, COLOR_YELLOW,
        COLOR_GREEN, COLOR_CYAN, COLOR_BLUE,   COLOR_MAGENTA,
    };
    if (brick == BRICK_HARD) {
        canvas_rect(x, y, BRICK_WIDTH, BRICK_HEIGHT, COLOR_GRAY);
        canvas_outline(x, y, BRICK_WIDTH, BRICK_HEIGHT, COLOR_WHITE);
    }
    else if (brick == BRICK_CRACKED) { // a black crack down the middle
        canvas_rect(x, y, BRICK_WIDTH, BRICK_HEIGHT, COLOR_GRAY);
        canvas_rect(x + BRICK_WIDTH / 2 - 1, y, 2, BRICK_HEIGHT, COLOR_BLACK);
    }
    else {
        canvas_rect(x, y, BRICK_WIDTH, BRICK_HEIGHT, colors[brick]);
    }
}

static void draw_bricks() {
    for (int row = 0; row < LEVEL_ROWS; ++row) {
        for (int column = 0; column < LEVEL_COLUMNS; ++column) {
            uint8_t brick = breakout.bricks[row][column];
            if (brick != BRICK_NONE) {
                draw_brick(BRICKS_LEFT + column * BRICK_SPACING_X,
                           BRICKS_TOP + row * BRICK_SPACING_Y, brick);
            }
        }
    }
}

static void draw_lives() {
    for (int life = 0; life < breakout.lives; ++life) {
        canvas_rect(CANVAS_WIDTH - 8 - life * 8, PLAY_TOP + 3, 5, 5, COLOR_RED);
    }
}

static void breakout_draw() {
    draw_bricks();
    canvas_rect((int)breakout.paddle_x, PADDLE_Y, breakout.paddle_width, PADDLE_HEIGHT,
                COLOR_WHITE);
    canvas_rect((int)breakout.ball_x, (int)breakout.ball_y, BALL_SIZE, BALL_SIZE, COLOR_YELLOW);

    canvas_text(2, PLAY_TOP + 3, "LEVEL", 1, COLOR_GRAY);
    canvas_number(36, PLAY_TOP + 3, breakout.level + 1, 1, COLOR_GRAY);
    draw_lives();

    if (breakout.ball_on_paddle) {
        canvas_text_centered(150, "PRESS A TO LAUNCH", 1, COLOR_GRAY);
    }
}

static int breakout_score() {
    return breakout.score;
}

const game_t breakout_game = {
    .name = "BREAKOUT",
    .score_label = "POINTS",
    .start = breakout_start,
    .step = breakout_step,
    .draw = breakout_draw,
    .score = breakout_score,
};
