// air hockey: you defend the left goal. with a controller your mallet follows both tilt axes,
// on the two base buttons it slides up and down in front of your goal
#include <math.h>
#include <string.h>

#include "game.h"

#define RINK_LEFT        4
#define RINK_RIGHT       (CANVAS_WIDTH - 4)
#define RINK_TOP         (PLAY_TOP + 4)
#define RINK_BOTTOM      (CANVAS_HEIGHT - 4)
#define RINK_MIDDLE_X    ((RINK_LEFT + RINK_RIGHT) / 2)
#define GOAL_CENTER_Y    ((RINK_TOP + RINK_BOTTOM) / 2)
#define GOAL_HALF_WIDTH  30
#define MALLET_RADIUS    9
#define PUCK_RADIUS      5
#define MAX_SPEED        6.5f
#define FRICTION         0.994f           // the puck keeps this much of its speed each tick
#define BOUNCINESS       1.9f             // 2 is a perfect bounce off a mallet, 1 is no bounce
#define BUTTON_MALLET_X  (RINK_LEFT + 44) // fixed position on the base buttons
#define CPU_HOME_X       (RINK_RIGHT - 30)
#define FACE_OFF_TICKS   40
#define STUCK_PUCK_TICKS 300

typedef struct {
    float x, y; // centre
    float vx, vy;
} disc_t;

static struct {
    disc_t player, cpu, puck;
    float cpu_speed;
    float speed_multiplier; // from the ball_speed setting
    int goals_to_win, player_goals, cpu_goals;
    int face_off_timer;  // ticks before the puck moves after a goal
    int slow_puck_ticks; // how long the puck has been almost still
    uint32_t random_state;
} hockey;

// serves the puck toward whoever was just scored on (-1 = the player, +1 = the computer).
// it always starts moving, so it can never come to rest where nobody can reach it
static void face_off(int direction) {
    float vy = (float)random_below(&hockey.random_state, 200) / 100.0f - 1.0f; // -1..1
    hockey.puck = (disc_t){RINK_MIDDLE_X + direction * 30.0f, GOAL_CENTER_Y, direction * 1.6f, vy};
    hockey.cpu.x = CPU_HOME_X;
    hockey.cpu.y = GOAL_CENTER_Y;
    hockey.slow_puck_ticks = 0;
    hockey.face_off_timer = FACE_OFF_TICKS;
}

static void hockey_start(const config_t* config, uint32_t random_seed) {
    memset(&hockey, 0, sizeof(hockey));
    hockey.random_state = random_seed | 1u;
    hockey.cpu_speed = 2.1f * config->ai_skill / 100.0f;
    hockey.speed_multiplier = config->ball_speed / 100.0f;
    hockey.goals_to_win = config->hockey_win;
    hockey.player.x = RINK_LEFT + 40;
    hockey.player.y = GOAL_CENTER_Y;
    face_off(-1);
}

// your mallet goes straight to where the stick points, within your half of the rink
static void move_player_mallet(const game_input_t* input) {
    float lowest_y = RINK_TOP + MALLET_RADIUS;
    float highest_y = RINK_BOTTOM - MALLET_RADIUS;
    float x, y;
    if (input->has_stick_y) {
        x = stick_to_range(input->stick_x, RINK_LEFT + MALLET_RADIUS,
                           RINK_MIDDLE_X - MALLET_RADIUS);
        y = stick_to_range(input->stick_y, lowest_y, highest_y);
    }
    else {
        x = BUTTON_MALLET_X;
        y = stick_to_range(input->stick_x, lowest_y, highest_y);
    }
    // its speed is how far it moved, which is how hard it hits the puck
    hockey.player.vx = clampf(x - hockey.player.x, -MAX_SPEED, MAX_SPEED);
    hockey.player.vy = clampf(y - hockey.player.y, -MAX_SPEED, MAX_SPEED);
    hockey.player.x = x;
    hockey.player.y = y;
}

// where the computer wants its mallet to be
static void choose_cpu_target(float* target_x, float* target_y) {
    const disc_t* puck = &hockey.puck;
    const disc_t* cpu = &hockey.cpu;
    *target_x = CPU_HOME_X;
    *target_y = GOAL_CENTER_Y;

    bool puck_on_cpu_side = puck->x > RINK_MIDDLE_X;
    if (puck_on_cpu_side) {
        bool behind_puck = cpu->x > puck->x + 4; // between the puck and its own goal
        if (behind_puck) {
            *target_x = puck->x - 6; // drive through it
            *target_y = puck->y;
        }
        else { // go around it instead of knocking it into its own goal
            *target_x = puck->x + 16;
            *target_y = puck->y + (cpu->y > puck->y ? 22.0f : -22.0f);
        }
    }
    else if (puck->vx > 0) {
        *target_y = puck->y; // line up with an incoming shot
    }
}

// the computer's mallet moves toward its target at a limited speed, within its half of the rink
static void move_cpu_mallet() {
    float target_x, target_y;
    choose_cpu_target(&target_x, &target_y);

    float step_x = clampf(target_x - hockey.cpu.x, -hockey.cpu_speed, hockey.cpu_speed);
    float step_y = clampf(target_y - hockey.cpu.y, -hockey.cpu_speed, hockey.cpu_speed);
    float x =
        clampf(hockey.cpu.x + step_x, RINK_MIDDLE_X + MALLET_RADIUS, RINK_RIGHT - MALLET_RADIUS);
    float y = clampf(hockey.cpu.y + step_y, RINK_TOP + MALLET_RADIUS, RINK_BOTTOM - MALLET_RADIUS);
    hockey.cpu.vx = x - hockey.cpu.x;
    hockey.cpu.vy = y - hockey.cpu.y;
    hockey.cpu.x = x;
    hockey.cpu.y = y;
}

// if the puck overlaps the mallet: pushes it out and bounces it, adding the mallet's own motion.
// returns true on a hit
static bool hit_puck_with(const disc_t* mallet) {
    disc_t* puck = &hockey.puck;
    float dx = puck->x - mallet->x;
    float dy = puck->y - mallet->y;
    float touching_distance = MALLET_RADIUS + PUCK_RADIUS;
    float distance_squared = dx * dx + dy * dy;
    if (distance_squared >= touching_distance * touching_distance) {
        return false;
    }
    if (distance_squared < 0.01f) { // exactly on top of each other: push straight out
        dx = 1.0f;
        dy = 0.0f;
        distance_squared = 1.0f;
    }

    // direction from the mallet to the puck
    float distance = sqrtf(distance_squared);
    float normal_x = dx / distance;
    float normal_y = dy / distance;
    puck->x = mallet->x + normal_x * touching_distance;
    puck->y = mallet->y + normal_y * touching_distance;

    // bounce as if the mallet were still, then add the mallet's own speed back
    float relative_vx = puck->vx - mallet->vx;
    float relative_vy = puck->vy - mallet->vy;
    float speed_toward_mallet = relative_vx * normal_x + relative_vy * normal_y;
    if (speed_toward_mallet < 0) {
        relative_vx -= BOUNCINESS * speed_toward_mallet * normal_x;
        relative_vy -= BOUNCINESS * speed_toward_mallet * normal_y;
    }
    puck->vx = relative_vx + mallet->vx;
    puck->vy = relative_vy + mallet->vy;
    return true;
}

static void move_puck(uint32_t* sounds) {
    disc_t* puck = &hockey.puck;
    puck->x += puck->vx * hockey.speed_multiplier;
    puck->y += puck->vy * hockey.speed_multiplier;
    puck->vx *= FRICTION;
    puck->vy *= FRICTION;

    if (hit_puck_with(&hockey.player) || hit_puck_with(&hockey.cpu)) {
        *sounds |= SFX_BIT(SFX_HIT);
    }
    puck->vx = clampf(puck->vx, -MAX_SPEED, MAX_SPEED);
    puck->vy = clampf(puck->vy, -MAX_SPEED, MAX_SPEED);
}

static void bounce_puck_off_side_walls(uint32_t* sounds) {
    disc_t* puck = &hockey.puck;
    if (puck->y < RINK_TOP + PUCK_RADIUS) {
        puck->y = RINK_TOP + PUCK_RADIUS;
        puck->vy = absf(puck->vy);
        *sounds |= SFX_BIT(SFX_WALL);
    }
    else if (puck->y > RINK_BOTTOM - PUCK_RADIUS) {
        puck->y = RINK_BOTTOM - PUCK_RADIUS;
        puck->vy = -absf(puck->vy);
        *sounds |= SFX_BIT(SFX_WALL);
    }
}

// at either end the puck bounces off the wall, unless it's lined up with the goal,
// in which case it scores once it's all the way in
static game_result_t check_end_walls(uint32_t* sounds) {
    disc_t* puck = &hockey.puck;
    bool lined_up_with_goal = absf(puck->y - GOAL_CENTER_Y) < GOAL_HALF_WIDTH - PUCK_RADIUS + 2;

    if (puck->x < RINK_LEFT + PUCK_RADIUS) { // the player's end
        if (!lined_up_with_goal) {
            puck->x = RINK_LEFT + PUCK_RADIUS;
            puck->vx = absf(puck->vx);
            *sounds |= SFX_BIT(SFX_WALL);
        }
        else if (puck->x < RINK_LEFT - PUCK_RADIUS) {
            *sounds |= SFX_BIT(SFX_POINT);
            hockey.cpu_goals++;
            if (hockey.cpu_goals >= hockey.goals_to_win) {
                return GAME_LOST;
            }
            face_off(-1);
        }
    }
    else if (puck->x > RINK_RIGHT - PUCK_RADIUS) { // the computer's end
        if (!lined_up_with_goal) {
            puck->x = RINK_RIGHT - PUCK_RADIUS;
            puck->vx = -absf(puck->vx);
            *sounds |= SFX_BIT(SFX_WALL);
        }
        else if (puck->x > RINK_RIGHT + PUCK_RADIUS) {
            *sounds |= SFX_BIT(SFX_POINT);
            hockey.player_goals++;
            if (hockey.player_goals >= hockey.goals_to_win) {
                return GAME_WON;
            }
            face_off(+1);
        }
    }
    return GAME_RUNNING;
}

// a puck that stops out of everyone's reach would stall the game, so serve it again
static void restart_stuck_puck() {
    bool almost_still = absf(hockey.puck.vx) + absf(hockey.puck.vy) < 0.05f;
    hockey.slow_puck_ticks = almost_still ? hockey.slow_puck_ticks + 1 : 0;
    if (hockey.slow_puck_ticks > STUCK_PUCK_TICKS) {
        face_off(-1);
    }
}

static game_result_t hockey_step(const game_input_t* input, uint32_t* sounds) {
    move_player_mallet(input);

    if (hockey.face_off_timer > 0) {
        hockey.face_off_timer--;
        return GAME_RUNNING;
    }

    move_cpu_mallet();
    move_puck(sounds);
    bounce_puck_off_side_walls(sounds);
    game_result_t result = check_end_walls(sounds);
    if (result != GAME_RUNNING) {
        return result;
    }
    restart_stuck_puck();
    return GAME_RUNNING;
}

static void draw_rink() {
    int width = RINK_RIGHT - RINK_LEFT;
    int height = RINK_BOTTOM - RINK_TOP;
    canvas_rect(RINK_LEFT, RINK_TOP, width, height, COLOR_DARK_BLUE);
    canvas_outline(RINK_LEFT - 2, RINK_TOP - 2, width + 4, height + 4, COLOR_WHITE); // 2 px wall
    canvas_outline(RINK_LEFT - 1, RINK_TOP - 1, width + 2, height + 2, COLOR_WHITE);
    canvas_rect(RINK_MIDDLE_X - 1, RINK_TOP, 2, height, COLOR_GRAY);
    canvas_outline(RINK_MIDDLE_X - 24, GOAL_CENTER_Y - 24, 48, 48, COLOR_GRAY);

    // goals: red marks in the end walls
    int goal_top = GOAL_CENTER_Y - GOAL_HALF_WIDTH;
    canvas_rect(RINK_LEFT - 2, goal_top, 2, 2 * GOAL_HALF_WIDTH, COLOR_RED);
    canvas_rect(RINK_RIGHT, goal_top, 2, 2 * GOAL_HALF_WIDTH, COLOR_RED);
}

// a disc with a smaller one of another colour in the middle
static void draw_mallet(const disc_t* mallet, uint8_t color, uint8_t center_color) {
    canvas_circle((int)mallet->x, (int)mallet->y, MALLET_RADIUS, color);
    canvas_circle((int)mallet->x, (int)mallet->y, 4, center_color);
}

static void hockey_draw() {
    draw_rink();
    canvas_number(RINK_MIDDLE_X - 34, RINK_TOP + 4, hockey.player_goals, 2, COLOR_WHITE);
    canvas_number(RINK_MIDDLE_X + 24, RINK_TOP + 4, hockey.cpu_goals, 2, COLOR_CYAN);

    draw_mallet(&hockey.player, COLOR_WHITE, COLOR_RED);
    draw_mallet(&hockey.cpu, COLOR_CYAN, COLOR_BLUE);
    canvas_circle((int)hockey.puck.x, (int)hockey.puck.y, PUCK_RADIUS, COLOR_YELLOW);
}

// how many goals you won by
static int hockey_score() {
    int margin = hockey.player_goals - hockey.cpu_goals;
    return margin > 0 ? margin : 0;
}

const game_t hockey_game = {
    .name = "AIR HOCKEY",
    .score_label = "MARGIN",
    .start = hockey_start,
    .step = hockey_step,
    .draw = hockey_draw,
    .score = hockey_score,
};
