// air hockey: you defend the left goal. with a controller the mallet follows both tilt axes,
// on the two base buttons it slides up and down in front of your goal
#include <math.h>
#include <string.h>

#include "game.h"

#define RINK_L   4
#define RINK_R   (CANVAS_W - 4)
#define RINK_T   (PLAY_TOP + 4)
#define RINK_B   (CANVAS_H - 4)
#define RINK_MID ((RINK_L + RINK_R) / 2)
#define GOAL_HALF 30 // half the goal opening
#define GOAL_Y   ((RINK_T + RINK_B) / 2)
#define MALLET_R 9
#define PUCK_R   5
#define MAX_SPEED 6.5f

typedef struct {
    float x, y, vx, vy;
} body_t;

static struct {
    body_t player, ai, puck;
    float ai_speed, speed_scale;
    int player_score, ai_score, win_score, idle_ticks, pause_ticks;
    uint32_t rng;
} g;

static void face_off(int toward) { // puck is served toward whoever was scored on
    // it always starts moving, so it can never come to rest where nobody can reach it
    float vy = (float)(rng_next(&g.rng) % 200) / 100.0f - 1.0f;
    g.puck = (body_t){RINK_MID + toward * 30.0f, GOAL_Y, toward * 1.6f, vy};
    g.ai.x = RINK_R - 30;
    g.ai.y = GOAL_Y;
    g.idle_ticks = 0;
    g.pause_ticks = 40;
}

static void hockey_init(const config_t* cfg, uint32_t seed) {
    memset(&g, 0, sizeof(g));
    g.rng = seed | 1u;
    g.ai_speed = 2.1f * cfg->ai_skill / 100.0f;
    g.speed_scale = cfg->ball_speed / 100.0f;
    g.win_score = cfg->hockey_win;
    g.player.x = RINK_L + 40;
    g.player.y = GOAL_Y;
    face_off(-1);
}

// pushes the puck out of a mallet and transfers the mallet's motion to it
static bool mallet_hit(const body_t* m) {
    float dx = g.puck.x - m->x, dy = g.puck.y - m->y;
    float min_dist = MALLET_R + PUCK_R;
    float d2 = dx * dx + dy * dy;
    if (d2 >= min_dist * min_dist) {
        return false;
    }
    if (d2 < 0.01f) { // exactly on top of each other: push straight out
        dx = 1.0f;
        dy = 0.0f;
        d2 = 1.0f;
    }
    float dist = sqrtf(d2);
    float nx = dx / dist, ny = dy / dist;
    g.puck.x = m->x + nx * min_dist;
    g.puck.y = m->y + ny * min_dist;
    // bounce in the mallet's frame of reference, then add the mallet's own speed
    float rvx = g.puck.vx - m->vx, rvy = g.puck.vy - m->vy;
    float along = rvx * nx + rvy * ny;
    if (along < 0) {
        rvx -= 1.9f * along * nx;
        rvy -= 1.9f * along * ny;
    }
    g.puck.vx = rvx + m->vx;
    g.puck.vy = rvy + m->vy;
    return true;
}

static void move_ai() {
    float tx = RINK_R - 30, ty = GOAL_Y;
    bool puck_on_my_side = g.puck.x > RINK_MID;
    if (puck_on_my_side) {
        if (g.ai.x > g.puck.x + 4) { // behind the puck (goal side): drive through it
            tx = g.puck.x - 6;
            ty = g.puck.y;
        }
        else { // wrong side of it: go around instead of knocking it into our own goal
            tx = g.puck.x + 16;
            ty = g.puck.y + (g.ai.y > g.puck.y ? 22.0f : -22.0f);
        }
    }
    else if (g.puck.vx > 0) {
        ty = g.puck.y; // line up with an incoming shot
    }
    float dx = clampf(tx - g.ai.x, -g.ai_speed, g.ai_speed);
    float dy = clampf(ty - g.ai.y, -g.ai_speed, g.ai_speed);
    float nx = clampf(g.ai.x + dx, RINK_MID + MALLET_R, RINK_R - MALLET_R);
    float ny = clampf(g.ai.y + dy, RINK_T + MALLET_R, RINK_B - MALLET_R);
    g.ai.vx = nx - g.ai.x;
    g.ai.vy = ny - g.ai.y;
    g.ai.x = nx;
    g.ai.y = ny;
}

static game_result_t hockey_step(const ctl_t* ctl, uint32_t* sfx) {
    // player mallet: absolute position from the stick, limited to the left half
    float px, py;
    if (ctl->has_y) {
        px = RINK_L + MALLET_R + (ctl->x + 1.0f) * 0.5f * (RINK_MID - RINK_L - 2 * MALLET_R);
        py = RINK_T + MALLET_R + (ctl->y + 1.0f) * 0.5f * (RINK_B - RINK_T - 2 * MALLET_R);
    }
    else {
        px = RINK_L + 44;
        py = RINK_T + MALLET_R + (ctl->x + 1.0f) * 0.5f * (RINK_B - RINK_T - 2 * MALLET_R);
    }
    g.player.vx = clampf(px - g.player.x, -MAX_SPEED, MAX_SPEED);
    g.player.vy = clampf(py - g.player.y, -MAX_SPEED, MAX_SPEED);
    g.player.x = px;
    g.player.y = py;

    if (g.pause_ticks > 0) { // short freeze after a goal
        g.pause_ticks--;
        return GAME_RUNNING;
    }
    move_ai();

    g.puck.x += g.puck.vx * g.speed_scale;
    g.puck.y += g.puck.vy * g.speed_scale;
    g.puck.vx *= 0.994f; // a little friction
    g.puck.vy *= 0.994f;

    if (mallet_hit(&g.player) || mallet_hit(&g.ai)) {
        *sfx |= SFX_BIT(SFX_HIT);
    }
    g.puck.vx = clampf(g.puck.vx, -MAX_SPEED, MAX_SPEED);
    g.puck.vy = clampf(g.puck.vy, -MAX_SPEED, MAX_SPEED);

    if (g.puck.y < RINK_T + PUCK_R) {
        g.puck.y = RINK_T + PUCK_R;
        g.puck.vy = absf(g.puck.vy);
        *sfx |= SFX_BIT(SFX_WALL);
    }
    else if (g.puck.y > RINK_B - PUCK_R) {
        g.puck.y = RINK_B - PUCK_R;
        g.puck.vy = -absf(g.puck.vy);
        *sfx |= SFX_BIT(SFX_WALL);
    }

    bool in_goal_mouth = absf(g.puck.y - GOAL_Y) < GOAL_HALF - PUCK_R + 2;
    if (g.puck.x < RINK_L + PUCK_R) {
        if (in_goal_mouth) {
            if (g.puck.x < RINK_L - PUCK_R) {
                *sfx |= SFX_BIT(SFX_POINT);
                if (++g.ai_score >= g.win_score) {
                    return GAME_LOST;
                }
                face_off(-1);
            }
        }
        else {
            g.puck.x = RINK_L + PUCK_R;
            g.puck.vx = absf(g.puck.vx);
            *sfx |= SFX_BIT(SFX_WALL);
        }
    }
    else if (g.puck.x > RINK_R - PUCK_R) {
        if (in_goal_mouth) {
            if (g.puck.x > RINK_R + PUCK_R) {
                *sfx |= SFX_BIT(SFX_POINT);
                if (++g.player_score >= g.win_score) {
                    return GAME_WON;
                }
                face_off(+1);
            }
        }
        else {
            g.puck.x = RINK_R - PUCK_R;
            g.puck.vx = -absf(g.puck.vx);
            *sfx |= SFX_BIT(SFX_WALL);
        }
    }

    // a puck that stops out of everyone's reach would stall the game: serve it again
    bool slow = absf(g.puck.vx) + absf(g.puck.vy) < 0.05f;
    g.idle_ticks = slow ? g.idle_ticks + 1 : 0;
    if (g.idle_ticks > 300) {
        face_off(-1);
    }
    return GAME_RUNNING;
}

static void hockey_draw() {
    canvas_rect(RINK_L, RINK_T, RINK_R - RINK_L, RINK_B - RINK_T, C_DKBLUE);
    canvas_frame(RINK_L - 2, RINK_T - 2, RINK_R - RINK_L + 4, RINK_B - RINK_T + 4, C_WHITE);
    canvas_frame(RINK_L - 1, RINK_T - 1, RINK_R - RINK_L + 2, RINK_B - RINK_T + 2, C_WHITE);
    canvas_rect(RINK_MID - 1, RINK_T, 2, RINK_B - RINK_T, C_GRAY);
    canvas_frame(RINK_MID - 24, GOAL_Y - 24, 48, 48, C_GRAY);
    // goal mouths: gaps in the end walls
    canvas_rect(RINK_L - 2, GOAL_Y - GOAL_HALF, 2, 2 * GOAL_HALF, C_RED);
    canvas_rect(RINK_R, GOAL_Y - GOAL_HALF, 2, 2 * GOAL_HALF, C_RED);
    canvas_number(RINK_MID - 34, RINK_T + 4, g.player_score, 2, C_WHITE);
    canvas_number(RINK_MID + 24, RINK_T + 4, g.ai_score, 2, C_CYAN);

    canvas_circle((int)g.player.x, (int)g.player.y, MALLET_R, C_WHITE);
    canvas_circle((int)g.player.x, (int)g.player.y, 4, C_RED);
    canvas_circle((int)g.ai.x, (int)g.ai.y, MALLET_R, C_CYAN);
    canvas_circle((int)g.ai.x, (int)g.ai.y, 4, C_BLUE);
    canvas_circle((int)g.puck.x, (int)g.puck.y, PUCK_R, C_YELLOW);
}

static int hockey_score() {
    int margin = g.player_score - g.ai_score;
    return margin > 0 ? margin : 0;
}

const game_def_t hockey_game = {"AIR HOCKEY", "MARGIN", hockey_init, hockey_step, hockey_draw,
                                hockey_score};
