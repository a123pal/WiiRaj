// tilt racing: steer around slower cars. the road speeds up the further you get
#include <string.h>

#include "game.h"

#define ROAD_LEFT           70
#define ROAD_WIDTH          180
#define LANES               4
#define LANE_WIDTH          (ROAD_WIDTH / LANES)
#define CAR_WIDTH           16
#define CAR_HEIGHT          24
#define PLAYER_Y            (CANVAS_HEIGHT - CAR_HEIGHT - 8)
#define MAX_TRAFFIC         8
#define TRAFFIC_SPEED       0.7f // relative to the road, so you catch up with traffic
#define SAFE_TICKS          90   // no crashes for a moment after one
#define LANE_MARK_SPACING   24
#define SPEED_DISPLAY_SCALE 40 // road speed shown as km/h on screen

typedef struct {
    bool active;
    float y; // top edge
    int lane;
    uint8_t color;
} traffic_car_t;

static struct {
    float player_x; // left edge of your car
    float distance; // how far you've driven, in pixels
    float distance_to_next_car;
    float speed_multiplier; // from the ball_speed setting
    int lives;
    int safe_timer; // ticks of not being able to crash left
    traffic_car_t traffic[MAX_TRAFFIC];
    int last_spawn_lane;
    uint32_t random_state;
} race;

// starts slow and speeds up the further you get, up to a limit
static float road_speed() {
    float speed = 2.0f + race.distance / 1800.0f;
    if (speed > 6.0f) {
        speed = 6.0f;
    }
    return speed * race.speed_multiplier;
}

static float lane_car_x(int lane) {
    return ROAD_LEFT + lane * LANE_WIDTH + (LANE_WIDTH - CAR_WIDTH) / 2.0f;
}

static void racing_start(const config_t* config, uint32_t random_seed) {
    memset(&race, 0, sizeof(race));
    race.random_state = random_seed | 1u;
    race.lives = config->racing_lives;
    race.speed_multiplier = config->ball_speed / 100.0f;
    race.player_x = ROAD_LEFT + (ROAD_WIDTH - CAR_WIDTH) / 2.0f;
    race.distance_to_next_car = 60;
    race.last_spawn_lane = -1;
}

// never two cars in a row in the same lane, so there is always a way through
static int pick_spawn_lane() {
    int lane = (int)random_below(&race.random_state, LANES);
    if (lane == race.last_spawn_lane) {
        int shift = 1 + (int)random_below(&race.random_state, LANES - 1);
        lane = (lane + shift) % LANES;
    }
    race.last_spawn_lane = lane;
    return lane;
}

static void spawn_traffic_car() {
    static const uint8_t colors[] = {COLOR_RED,     COLOR_YELLOW, COLOR_CYAN,
                                     COLOR_MAGENTA, COLOR_ORANGE, COLOR_WHITE};
    for (int i = 0; i < MAX_TRAFFIC; ++i) {
        traffic_car_t* car = &race.traffic[i];
        if (car->active) {
            continue;
        }
        car->active = true;
        car->lane = pick_spawn_lane();
        car->y = PLAY_TOP - CAR_HEIGHT; // just above the screen
        car->color = colors[random_below(&race.random_state, sizeof(colors))];
        return;
    }
}

static void spawn_traffic_when_due(float speed) {
    race.distance_to_next_car -= speed;
    if (race.distance_to_next_car <= 0) {
        spawn_traffic_car();
        // spaced out enough to change lanes in between
        race.distance_to_next_car = 95.0f + (float)random_below(&race.random_state, 60);
    }
}

static bool hits_player(const traffic_car_t* car) {
    return boxes_overlap(race.player_x, PLAYER_Y, CAR_WIDTH, CAR_HEIGHT, lane_car_x(car->lane),
                         car->y, CAR_WIDTH, CAR_HEIGHT);
}

static game_result_t move_traffic(float speed, uint32_t* sounds) {
    for (int i = 0; i < MAX_TRAFFIC; ++i) {
        traffic_car_t* car = &race.traffic[i];
        if (!car->active) {
            continue;
        }
        car->y += speed * TRAFFIC_SPEED;
        if (car->y > CANVAS_HEIGHT) {
            car->active = false; // passed
            continue;
        }
        if (race.safe_timer == 0 && hits_player(car)) {
            car->active = false;
            *sounds |= SFX_BIT(SFX_CRASH);
            race.lives--;
            if (race.lives <= 0) {
                return GAME_LOST;
            }
            race.safe_timer = SAFE_TICKS;
        }
    }
    return GAME_RUNNING;
}

static game_result_t racing_step(const game_input_t* input, uint32_t* sounds) {
    race.player_x =
        stick_to_range(input->stick_x, ROAD_LEFT + 2, ROAD_LEFT + ROAD_WIDTH - CAR_WIDTH - 2);

    float speed = road_speed();
    race.distance += speed;
    if (race.safe_timer > 0) {
        race.safe_timer--;
    }

    spawn_traffic_when_due(speed);
    return move_traffic(speed, sounds);
}

static void draw_road() {
    canvas_rect(0, PLAY_TOP, CANVAS_WIDTH, PLAY_HEIGHT, COLOR_DARK_GREEN); // grass
    canvas_rect(ROAD_LEFT, PLAY_TOP, ROAD_WIDTH, PLAY_HEIGHT, COLOR_DARK_GRAY);
    canvas_rect(ROAD_LEFT - 3, PLAY_TOP, 3, PLAY_HEIGHT, COLOR_WHITE);
    canvas_rect(ROAD_LEFT + ROAD_WIDTH, PLAY_TOP, 3, PLAY_HEIGHT, COLOR_WHITE);

    // dashed lane lines, moving down the screen as you drive
    int scroll = (int)race.distance % LANE_MARK_SPACING;
    for (int lane = 1; lane < LANES; ++lane) {
        int x = ROAD_LEFT + lane * LANE_WIDTH - 1;
        for (int y = PLAY_TOP - LANE_MARK_SPACING + scroll; y < CANVAS_HEIGHT;
             y += LANE_MARK_SPACING) {
            int top = y < PLAY_TOP ? PLAY_TOP : y; // don't draw over the status bar
            canvas_rect(x, top, 2, y + LANE_MARK_SPACING / 2 - top, COLOR_GRAY);
        }
    }
}

static void draw_car(int x, int y, uint8_t color) {
    canvas_rect(x, y, CAR_WIDTH, CAR_HEIGHT, color);
    canvas_rect(x + 2, y + 5, CAR_WIDTH - 4, 5, COLOR_DARK_BLUE);  // windscreen
    canvas_rect(x + 2, y + 17, CAR_WIDTH - 4, 3, COLOR_DARK_BLUE); // rear window
    int left_wheels_x = x - 1, right_wheels_x = x + CAR_WIDTH - 1;
    canvas_rect(left_wheels_x, y + 3, 2, 5, COLOR_BLACK);
    canvas_rect(right_wheels_x, y + 3, 2, 5, COLOR_BLACK);
    canvas_rect(left_wheels_x, y + 16, 2, 5, COLOR_BLACK);
    canvas_rect(right_wheels_x, y + 16, 2, 5, COLOR_BLACK);
}

static void draw_traffic() {
    for (int i = 0; i < MAX_TRAFFIC; ++i) {
        const traffic_car_t* car = &race.traffic[i];
        // cars still entering would overlap the status bar
        if (car->active && car->y >= PLAY_TOP) {
            draw_car((int)lane_car_x(car->lane), (int)car->y, car->color);
        }
    }
}

static void draw_lives_and_speed() {
    for (int life = 0; life < race.lives; ++life) {
        canvas_rect(6 + life * 9, PLAY_TOP + 5, 6, 6, COLOR_RED);
    }
    canvas_text(CANVAS_WIDTH - 62, PLAY_TOP + 5, "KM/H", 1, COLOR_WHITE);
    canvas_number(CANVAS_WIDTH - 34, PLAY_TOP + 5, (int)(road_speed() * SPEED_DISPLAY_SCALE), 1,
                  COLOR_WHITE);
}

static void racing_draw() {
    draw_road();
    draw_traffic();

    bool blink_off = race.safe_timer > 0 && (race.safe_timer / 6) % 2 == 1;
    if (!blink_off) { // your car blinks for a moment after a crash
        draw_car((int)race.player_x, PLAYER_Y, COLOR_GREEN);
    }
    draw_lives_and_speed();
}

static int racing_score() {
    return (int)(race.distance / 10.0f);
}

const game_t racing_game = {
    .name = "TILT RACING",
    .score_label = "DISTANCE",
    .start = racing_start,
    .step = racing_step,
    .draw = racing_draw,
    .score = racing_score,
};
