#include "MiniFB_enums.h"
#include "MiniFB_macros.h"
#include <MiniFB.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>

#define FPS 60
#define WINDOW_WIDTH 1920
#define WINDOW_HEIGHT 1080
#define MIN(x, y) ((x < y) ? x : y)
#define MAX(x, y) ((x > y) ? x : y)

// starfield
#define STAR_COUNT 1000

// sun
#define SUN_RADIUS 50
#define SUN_VY -1

// earth
#define EARTH_Y 660
#define EARTH_RADIUS 300
#define EARTH_SHADOW_Y (EARTH_Y + 50)
#define EARTH_SHADOW_RADIUS 320

// moon
#define MOON_VY 10
#define MOON_RADIUS 1200
#define MOON_COLOR MFB_RGB(10, 10, 10)

// letterboxing
// space odyssey has a 2.35:1 ratio
// height = (1080 - 1920/2.35)*0.5
#define LETTERBOXING_HEIGHT 131

struct GameState {
    bool sun_visible;
    float sun_y;
    float moon_x;
    float moon_y;
    float earth_x;
    float earth_y;
    uint32_t stars_x[STAR_COUNT];
    uint32_t stars_y[STAR_COUNT];
};

// utils
void log_info(char *msg);
void log_error(char *msg);

// game state
void init(struct GameState *state);
void update(struct GameState *state, double delta_t);

// draw
void draw(const struct GameState *state, uint32_t *buffer);
void draw_moon(const struct GameState *state, uint32_t *buffer);

// primitives
void set_pixel(uint32_t *buffer, uint32_t x, uint32_t y, uint32_t color);
void draw_rect_fill(uint32_t *buffer, uint32_t x, uint32_t y, uint32_t width,
                    uint32_t height, uint32_t color);
void draw_circle(uint32_t *buffer, float cx, float cy, float r, uint32_t color);
void draw_circle_fill(uint32_t *buffer, float cx, float cy, float r,
                      uint32_t color);

int main() {
    // Init game state
    struct GameState state = {};
    init(&state);
    float speed = 1.0; // note that the speed can be negative

    // Init window
    struct mfb_window *window =
        mfb_open_ex("earthrise", WINDOW_WIDTH, WINDOW_HEIGHT,
                    MFB_WF_RESIZABLE | MFB_WF_FULLSCREEN);
    if (!window) {
        log_error("Can't create window");
        return 1;
    }

    uint32_t buffer[WINDOW_WIDTH * WINDOW_HEIGHT] = {0};

    // Infinite loop
    mfb_set_target_fps(FPS);
    struct mfb_timer *timer = mfb_timer_create();
    while (mfb_wait_sync(window)) {
        double delta_t = mfb_timer_delta(timer);

        // get controls
        const uint8_t *key_buffer = mfb_get_key_buffer(window);

        // TODO this should really be part of update()
        if (key_buffer[MFB_KB_KEY_P]) {
            speed = 0; // pause
        }
        if (key_buffer[MFB_KB_KEY_DOWN]) {
            speed -= 0.1;
            printf("game speed decreased: %.1f\n", speed);
        } else if (key_buffer[MFB_KB_KEY_UP]) {
            speed += 0.1;
            printf("game speed increased: %.1f\n", speed);
        }

        if (key_buffer[MFB_KB_KEY_RIGHT]) {
            // fast-forward
            delta_t += 1;
        } else if (key_buffer[MFB_KB_KEY_LEFT]) {
            // rewind
            delta_t -= 1;
        }

        // Update game state
        update(&state, delta_t * speed);

        // Draw
        draw(&state, buffer);
        // Update window
        int state = mfb_update_ex(window, buffer, WINDOW_WIDTH, WINDOW_HEIGHT);
        if (state == -1) {
            log_info("exit");
            break;
        }
        if (state != MFB_STATE_OK) {
            log_error("failed to update window");
            return 1;
        }
    }
    mfb_timer_destroy(timer);
    return 0;
}

void log_info(char *msg) { printf("INFO %s\n", msg); }
void log_error(char *msg) { printf("ERROR %s\n", msg); }

void init(struct GameState *state) {
    srand(0);

    // starfield
    for (int s = 0; s < STAR_COUNT; s++) {
        state->stars_x[s] = rand() % WINDOW_WIDTH;
        state->stars_y[s] = rand() % WINDOW_HEIGHT;
    }

    // sun
    state->sun_visible = false;
    state->sun_y = EARTH_Y - EARTH_RADIUS + SUN_RADIUS;

    // moon
    state->moon_x = WINDOW_WIDTH * 0.5;
    state->moon_y = WINDOW_HEIGHT + 400;
}

void update(struct GameState *state, double delta_t) {
    // starfield

    // sun
    if (state->moon_y - MOON_RADIUS >= EARTH_Y - EARTH_RADIUS) {
        state->sun_visible = true;
    } else {
        state->sun_visible = false;
    }
    if (state->sun_visible) {
        state->sun_y += delta_t * SUN_VY;
    }
    // moon
    state->moon_y += delta_t * MOON_VY;
}

void draw(const struct GameState *state, uint32_t *buffer) {
    // starfield
    draw_rect_fill(buffer, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, MFB_RGB(0, 0, 0));
    for (uint32_t s = 0; s < STAR_COUNT; s++) {
        set_pixel(buffer, state->stars_x[s], state->stars_y[s],
                  MFB_RGB(255, 255, 255));
    }
    // sun
    if (state->sun_visible) {
        draw_circle_fill(buffer, WINDOW_WIDTH / 2, state->sun_y, SUN_RADIUS,
                         MFB_RGB(255, 255, 255));
    }
    // earth
    draw_circle_fill(buffer, WINDOW_WIDTH / 2, EARTH_Y, EARTH_RADIUS,
                     MFB_RGB(0, 0, 255));
    // earth shadow
    draw_circle_fill(buffer, WINDOW_WIDTH / 2, EARTH_SHADOW_Y,
                     EARTH_SHADOW_RADIUS, MFB_RGB(0, 0, 0));
    // moon
    draw_moon(state, buffer);

    // letterboxing
    draw_rect_fill(buffer, 0, 0, WINDOW_WIDTH, LETTERBOXING_HEIGHT, 0);
    draw_rect_fill(buffer, 0, WINDOW_HEIGHT - LETTERBOXING_HEIGHT, WINDOW_WIDTH,
                   LETTERBOXING_HEIGHT, 0);
}

void draw_moon(const struct GameState *state, uint32_t *buffer) {
    draw_circle_fill(buffer, state->moon_x, state->moon_y, MOON_RADIUS,
                     MOON_COLOR);
}

void set_pixel(uint32_t *buffer, uint32_t x, uint32_t y, uint32_t color) {
    // TODO check 0 <= r,g,b < 256
    if (x < WINDOW_WIDTH && y < WINDOW_HEIGHT) {
        // ignore out-of-bounds pixels
        buffer[y * WINDOW_WIDTH + x] = color;
    }
}

void draw_rect_fill(uint32_t *buffer, uint32_t x, uint32_t y, uint32_t width,
                    uint32_t height, uint32_t color) {
    for (uint32_t dx = 0; dx < width; dx++) {
        for (uint32_t dy = 0; dy < height; dy++) {
            set_pixel(buffer, x + dx, y + dy, color);
        }
    }
}

void draw_circle(uint32_t *buffer, float cx, float cy, float r,
                 uint32_t color) {
    // TODO requires sqrtf. Implement Bresenham one day?
    // https://github.com/aucoindujeu/Atelier-C-Demo-effects/blob/main/atelier_minifb.md#trac%C3%A9-de-cercle
    float dx = r;
    float dy = 0;
    while (dy < dx) {
        set_pixel(buffer, (uint32_t)(cx + dx), (uint32_t)(cy + dy), color);
        set_pixel(buffer, (uint32_t)(cx - dx), (uint32_t)(cy + dy), color);
        set_pixel(buffer, (uint32_t)(cx + dx), (uint32_t)(cy - dy), color);
        set_pixel(buffer, (uint32_t)(cx - dx), (uint32_t)(cy - dy), color);

        set_pixel(buffer, (uint32_t)(cx + dy), (uint32_t)(cy + dx), color);
        set_pixel(buffer, (uint32_t)(cx - dy), (uint32_t)(cy + dx), color);
        set_pixel(buffer, (uint32_t)(cx + dy), (uint32_t)(cy - dx), color);
        set_pixel(buffer, (uint32_t)(cx - dy), (uint32_t)(cy - dx), color);

        dy++;
        dx = sqrtf(r * r - dy * dy);
    }
}

void draw_circle_fill(uint32_t *buffer, float cx, float cy, float r,
                      uint32_t color) {
    uint32_t x0 = MIN(MAX(cx - r, 0), WINDOW_WIDTH);
    uint32_t x1 = MIN(MAX(cx + r, 0), WINDOW_WIDTH);
    uint32_t y0 = MIN(MAX(cy - r, 0), WINDOW_HEIGHT);
    uint32_t y1 = MIN(MAX(cy + r, 0), WINDOW_HEIGHT);
    for (int x = x0; x <= x1; x++) {
        for (int y = y0; y <= y1; y++) {
            if (sqrtf(pow(x - cx, 2) + pow(y - cy, 2)) <= r) {
                set_pixel(buffer, (uint32_t)x, (uint32_t)y, color);
            }
        }
    }
}