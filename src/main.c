#include <MiniFB.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>

#include "MiniFB_enums.h"
#include "MiniFB_macros.h"
#include "miniaudio.h"

#define FPS 30
#define WINDOW_WIDTH 1920
#define WINDOW_HEIGHT 1080
#define MIN(x, y) ((x < y) ? x : y)
#define MAX(x, y) ((x > y) ? x : y)

// fast asin/acos
#define SIN_TABLE_SIZE 1024
static float ASIN_TABLE[SIN_TABLE_SIZE];
static float ACOS_TABLE[SIN_TABLE_SIZE];

void init_sin_tables() {
    for (int i = 0; i < SIN_TABLE_SIZE; i++) {
        ASIN_TABLE[i] = asinf(2. * i / SIN_TABLE_SIZE - 1);
        ACOS_TABLE[i] = acosf(2. * i / SIN_TABLE_SIZE - 1);
    }
}
#define ASINF(x) ASIN_TABLE[(int)(SIN_TABLE_SIZE * (x + 1) * 0.5)]
#define ACOSF(x) ACOS_TABLE[(int)(SIN_TABLE_SIZE * (x + 1) * 0.5)]

// starfield
#define STAR_COUNT 1000

// sun
#define SUN_RADIUS 30
#define SUN_VY -2
#define SUN_HALO_RADIUS 1000

// earth
#define EARTH_Y 660
#define EARTH_RADIUS 300
#define EARTH_SHADOW_Y (EARTH_Y + 50)
#define EARTH_SHADOW_RADIUS 320

// moon
#define MOON_VY 12
#define MOON_RADIUS 1200
#define MOON_COLOR MFB_RGB(10, 10, 10)

// letterboxing
// space odyssey has a 2.35:1 ratio
// height = (1080 - 1920/2.35)*0.5
#define LETTERBOXING_HEIGHT 131

// perlin noise
#define PERLIN_GRID_SIZE 16
#define PERLIN_GRID_WIDTH (WINDOW_WIDTH / PERLIN_GRID_SIZE)
#define PERLIN_SAMPLE_COUNT ((WINDOW_HEIGHT * WINDOW_WIDTH) / (PERLIN_GRID_SIZE * PERLIN_GRID_SIZE))
#define PERLIN_INDEX(x, y) ((y * WINDOW_WIDTH) / PERLIN_GRID_SIZE + x)

// fade out
#define FADE_OUT_DURATION 10

struct GameState {
    double t;
    bool is_sun_visible;
    float sun_y;
    float moon_x;
    float moon_y;
    float earth_x;
    float earth_y;
    uint32_t stars_x[STAR_COUNT];
    uint32_t stars_y[STAR_COUNT];

    float* perlin_noise;
    float fade;
};

// utils
void log_info(char* msg);
void log_error(char* msg);
float squaref(float f);

// game state
void init(struct GameState* state);
void update(struct GameState* state, double delta_t);

// draw
void draw(const struct GameState* state, uint32_t* buffer);
void draw_earth(const struct GameState* state, uint32_t* buffer);
void draw_moon(const struct GameState* state, uint32_t* buffer);
void draw_sun_halo(const struct GameState* state, uint32_t* buffer);

// primitives
float perlin(const float* perlin_grad_x, const float* perlin_grad_y, uint32_t x, uint32_t y);
float interpolate(float val0, float val1, float w);
float scalar(float x0, float y0, float x1, float y1);
void set_pixel(uint32_t* buffer, uint32_t x, uint32_t y, uint32_t color);
float get_pixel_interpolated(float* image, uint32_t width, uint32_t height, float x, float y);
void draw_rect_fill(uint32_t* buffer, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color);
void draw_circle(uint32_t* buffer, float cx, float cy, float r, uint32_t color);
void draw_circle_fill(uint32_t* buffer, float cx, float cy, float r, uint32_t color);

int main() {
    // init various stuff
    init_sin_tables();

    // Init game state
    struct GameState state = {};
    init(&state);
    float speed = 1.0;  // note that the speed can be negative

    // Init window
    struct mfb_window* window = mfb_open_ex("earthrise", WINDOW_WIDTH, WINDOW_HEIGHT, MFB_WF_RESIZABLE | MFB_WF_FULLSCREEN);
    if (!window) {
        log_error("Can't create window");
        return 1;
    }

    // init sound engine
    ma_engine audio_engine;
    ma_result audio_engine_init_result = ma_engine_init(NULL, &audio_engine);
    if (audio_engine_init_result != MA_SUCCESS) {
        log_error("could not initialize audio engine");
        return 1;
    }
    ma_sound soundtrack;
    ma_sound_init_from_file(&audio_engine, "../src/2001.mp3", MA_SOUND_FLAG_STREAM, NULL, NULL, &soundtrack);
    ma_sound_set_fade_start_in_milliseconds(&soundtrack, 0, 1, 2000, 0);
    ma_sound_start(&soundtrack);

    uint32_t buffer[WINDOW_WIDTH * WINDOW_HEIGHT] = {0};

    // Infinite loop
    mfb_set_target_fps(FPS);
    struct mfb_timer* timer = mfb_timer_create();
    while (mfb_wait_sync(window)) {
        double delta_t = mfb_timer_delta(timer);

        // get controls
        const uint8_t* key_buffer = mfb_get_key_buffer(window);

        // TODO this should really be part of update()
        bool restart_soundtrack = false;
        if (key_buffer[MFB_KB_KEY_P]) {
            speed = 0;  // pause
            restart_soundtrack = true;
            printf("game paused (speed=0)\n");
        }
        if (key_buffer[MFB_KB_KEY_1] || key_buffer[MFB_KB_KEY_N]) {
            speed = 1;
            restart_soundtrack = true;
            printf("game speed reset (speed=1)\n");
        }
        if (key_buffer[MFB_KB_KEY_DOWN]) {
            speed -= 0.1;
            restart_soundtrack = true;
            printf("game speed decreased: %.1f\n", speed);
        } else if (key_buffer[MFB_KB_KEY_UP]) {
            speed += 0.1;
            restart_soundtrack = true;
            printf("game speed increased: %.1f\n", speed);
        }
        if (key_buffer[MFB_KB_KEY_RIGHT]) {
            // fast-forward
            delta_t += 1;
            restart_soundtrack = true;
        } else if (key_buffer[MFB_KB_KEY_LEFT]) {
            // rewind
            delta_t -= 1;
            restart_soundtrack = true;
        }
        if (key_buffer[MFB_KB_KEY_R]) {
            // restart
            delta_t = -state.t;
            restart_soundtrack = true;
        }

        // Update game state
        update(&state, delta_t * speed);

        // Check soundtrack
        if (restart_soundtrack) {
            ma_sound_stop(&soundtrack);
            ma_sound_seek_to_second(&soundtrack, state.t);
            if (speed > 0) {
                ma_sound_start(&soundtrack);
            }
        }

        // Draw
        draw(&state, buffer);

        // Update window
        int window_creation_state = mfb_update_ex(window, buffer, WINDOW_WIDTH, WINDOW_HEIGHT);
        if (window_creation_state == -1) {
            log_info("exit");
            break;
        }
        if (window_creation_state != MFB_STATE_OK) {
            log_error("failed to update window");
            return 1;
        }

        // Exit after 1min40
        if (state.t > 100) {
            break;
        }
    }

    // destroy
    mfb_timer_destroy(timer);
    if (state.perlin_noise) {
        free(state.perlin_noise);
    }
    ma_engine_uninit(&audio_engine);
    return 0;
}

void log_info(char* msg) { printf("INFO %s\n", msg); }
void log_error(char* msg) { printf("ERROR %s\n", msg); }
float squaref(float x) { return x * x; }
float squarei(int x) { return x * x; }

void init(struct GameState* state) {
    srand(0);

    // global variables
    state->t = 0;
    state->fade = 1;

    // perlin gradient field
    float perlin_grad_x[PERLIN_SAMPLE_COUNT];
    float perlin_grad_y[PERLIN_SAMPLE_COUNT];
    for (uint32_t p = 0; p < PERLIN_SAMPLE_COUNT; p++) {
        // each gradient is a unit vector
        float gradx = 0.001 * (rand() % 1000 - 500);
        float grady = 0.001 * (rand() % 1000 - 500);
        float grad_norm = sqrtf(gradx * gradx + grady * grady);
        perlin_grad_x[p] = gradx / grad_norm;
        perlin_grad_y[p] = grady / grad_norm;
    }
    // perlin noise
    state->perlin_noise = malloc(sizeof(float) * WINDOW_WIDTH * WINDOW_HEIGHT);
    for (uint32_t x = 0; x < WINDOW_WIDTH; x++) {
        for (uint32_t y = 0; y < WINDOW_HEIGHT; y++) {
            state->perlin_noise[y * WINDOW_WIDTH + x] = perlin(perlin_grad_x, perlin_grad_y, x, y);
        }
    }

    // starfield
    for (int s = 0; s < STAR_COUNT; s++) {
        state->stars_x[s] = rand() % WINDOW_WIDTH;
        state->stars_y[s] = rand() % WINDOW_HEIGHT;
    }

    // sun
    state->is_sun_visible = false;
    state->sun_y = EARTH_Y - EARTH_RADIUS + SUN_RADIUS;

    // moon: place it such that the sun shows up at t=19s
    state->moon_x = WINDOW_WIDTH * 0.5;
    // state->moon_y = WINDOW_HEIGHT + 250;
    state->moon_y = EARTH_Y - EARTH_RADIUS + MOON_RADIUS - MOON_VY * 19;
}

void update(struct GameState* state, double delta_t) {
    // printf("FPS: %.2f\n", (1 / delta_t));
    // global state
    if (state->t + delta_t < 0) {
        // don't rewind too much
        delta_t = -state->t;
    }
    state->t += delta_t;

    // starfield

    // sun
    if (state->moon_y - MOON_RADIUS >= EARTH_Y - EARTH_RADIUS) {
        state->is_sun_visible = true;
    } else {
        state->is_sun_visible = false;
    }
    if (state->is_sun_visible) {
        state->sun_y += delta_t * SUN_VY;
    }
    // moon
    state->moon_y += delta_t * MOON_VY;

    // fade at end of music
    if (state->t > 90) {
        state->fade -= delta_t / FADE_OUT_DURATION;
        if (state->fade < 0) state->fade = 0;
    }
}

void draw(const struct GameState* state, uint32_t* buffer) {
    // starfield
    draw_rect_fill(buffer, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, MFB_RGB(0, 0, 0));
    for (uint32_t s = 0; s < STAR_COUNT; s++) {
        int intensity = s % 5 * 40 + 55;
        set_pixel(buffer, state->stars_x[s], state->stars_y[s], MFB_RGB(intensity, intensity, intensity));
    }
    // sun
    if (state->is_sun_visible) {
        draw_circle_fill(buffer, WINDOW_WIDTH / 2., state->sun_y, SUN_RADIUS, MFB_RGB(255, 255, 255));
    }
    // earth
    draw_earth(state, buffer);

    // earth shadow
    draw_circle_fill(buffer, WINDOW_WIDTH / 2., EARTH_SHADOW_Y, EARTH_SHADOW_RADIUS, MFB_RGB(0, 0, 0));

    // sun halo
    if (state->is_sun_visible) {
        draw_sun_halo(state, buffer);
    }

    // moon
    draw_moon(state, buffer);

    // fade out
    if (state->fade < 1) {
        for (uint32_t i = 0; i < WINDOW_HEIGHT * WINDOW_WIDTH; i++) {
            uint32_t color = buffer[i];
            uint32_t r = (color >> 16) & 0xff;
            uint32_t g = (color >> 8) & 0xff;
            uint32_t b = color & 0xff;
            r *= state->fade;
            g *= state->fade;
            b *= state->fade;
            buffer[i] = MFB_RGB(r, g, b);
        }
    }

    // letterboxing
    draw_rect_fill(buffer, 0, 0, WINDOW_WIDTH, LETTERBOXING_HEIGHT, 0);
    draw_rect_fill(buffer, 0, WINDOW_HEIGHT - LETTERBOXING_HEIGHT, WINDOW_WIDTH, LETTERBOXING_HEIGHT, 0);
}

void draw_earth(const struct GameState* state, uint32_t* buffer) {
    int earth_x = WINDOW_WIDTH / 2.;

    int x0 = MIN(MAX(earth_x - EARTH_RADIUS, 0), WINDOW_WIDTH);
    int x1 = MIN(MAX(earth_x + EARTH_RADIUS, 0), WINDOW_WIDTH);
    int y0 = MIN(MAX(EARTH_Y - EARTH_RADIUS, 0), WINDOW_HEIGHT);
    int y1 = MIN(MAX(EARTH_Y + EARTH_RADIUS, 0), WINDOW_HEIGHT);

    float zoom = 1;
    int earth_radius_2 = squarei(EARTH_RADIUS);
    for (int x = x0; x < x1; x++) {
        int distance_earth_x2 = squarei(x - earth_x);
        for (int y = y0; y < y1; y++) {
            if (distance_earth_x2 + squarei(y - EARTH_Y) <= earth_radius_2) {
                float dx = (x - x0) * 1. / zoom;
                float dy = (y - y0) * 1. / zoom;
                float value = get_pixel_interpolated(state->perlin_noise, WINDOW_WIDTH, WINDOW_HEIGHT, dx, dy);  // in [-1, 1]

                uint32_t color;
                if (value < 0) {
                    // ocean
                    color = MFB_RGB(0, 0, (uint32_t)(255 * (value + 1)));
                } else {
                    // earth
                    color = MFB_RGB(0, (uint32_t)(value * 255), 0);
                }
                set_pixel(buffer, x, y, color);
            }
        }
    }
}

void draw_moon(const struct GameState* state, uint32_t* buffer) {
    uint32_t x0 = MIN(MAX(state->moon_x - MOON_RADIUS, 0), WINDOW_WIDTH);
    uint32_t x1 = MIN(MAX(state->moon_x + MOON_RADIUS, 0), WINDOW_WIDTH);
    uint32_t y0 = MIN(MAX(state->moon_y - MOON_RADIUS, 0), WINDOW_HEIGHT);
    uint32_t y1 = MIN(MAX(state->moon_y + MOON_RADIUS, 0), WINDOW_HEIGHT);

    float zoom = 2.;
    float darkness = 10.;
    float r2 = MOON_RADIUS * MOON_RADIUS;
    for (uint32_t x = x0; x <= x1; x++) {
        float dx2 = (x - state->moon_x) * (x - state->moon_x);
        float dy = sqrtf(r2 - dx2);
        uint32_t y0 = MIN(MAX(state->moon_y - dy, 0), WINDOW_HEIGHT);
        uint32_t y1 = MIN(MAX(state->moon_y + dy, 0), WINDOW_HEIGHT);
        float lon = ACOSF((state->moon_x - x) / MOON_RADIUS);  // [0, π]
        float dx = (x - x0) * 1. / zoom;
        for (uint32_t y = y0; y < y1; y++) {
            float dy = (y - y0) * 1. / zoom;

            // compute spherical coordinates
            float lat = ASINF((state->moon_y - y) / MOON_RADIUS);  // [-π/2, π/2]

            float noise_x = (lon / M_PI) * WINDOW_WIDTH / zoom;
            float noise_y = (lat / M_PI + 0.5) * WINDOW_HEIGHT / zoom;

            float value = get_pixel_interpolated(state->perlin_noise, WINDOW_WIDTH, WINDOW_HEIGHT, noise_x, noise_y);  // in [-1, 1]

            // set color in grey
            uint32_t color = (uint32_t)((value + 1) * 128 / darkness);
            set_pixel(buffer, x, y, MFB_RGB(color, color, color));
        }
    }
}

void draw_sun_halo(const struct GameState* state, uint32_t* buffer) {
    int sun_x = WINDOW_WIDTH / 2;
    int earth_x = WINDOW_WIDTH / 2;
    int earth_radius_2 = EARTH_RADIUS * EARTH_RADIUS;
    float sun_visible_portion = 1;
    float sun_y = state->sun_y;
    float sun_radius = SUN_RADIUS;
    if (state->sun_y + SUN_RADIUS > EARTH_Y - EARTH_RADIUS) {
        // sun center is below the earth horizon: we consider that the visible
        // sun has a center that is located in the middle of the visible sun
        // with a reduced radius
        sun_visible_portion = (EARTH_Y - EARTH_RADIUS - (state->sun_y - SUN_RADIUS)) / (2 * SUN_RADIUS);
        sun_y = 0.5 * (EARTH_Y - EARTH_RADIUS + state->sun_y - SUN_RADIUS);
        sun_radius = 0.5 * (EARTH_Y - EARTH_RADIUS - (state->sun_y - SUN_RADIUS));
    }

    for (uint32_t x = 0; x < WINDOW_WIDTH; x++) {
        float distance_center_x2 = pow((int)x - sun_x, 2);
        for (uint32_t y = 0; y < WINDOW_HEIGHT; y++) {
            float distance_earth_y2 = squaref((int)y - EARTH_Y);

            float distance_to_earth_center_2 = distance_center_x2 + squaref((int)y - EARTH_Y);
            float distance_to_sun = sqrtf(distance_center_x2 + squarei((int)y - (int)state->sun_y)) - SUN_RADIUS;
            if (distance_to_earth_center_2 < earth_radius_2) {
                // on earth we use the distance to virtual sun surface
                float distance_to_virtual_sun = sqrtf(squaref((int)x - sun_x) + squaref((int)y - (int)sun_y)) - sun_radius;
                distance_to_sun = distance_to_virtual_sun;
            }
            if (distance_to_sun < 0) {
                // on virtual sun disk
                distance_to_sun = 0;
            }
            uint32_t index = WINDOW_WIDTH * y + x;
            uint32_t color = buffer[index];
            uint32_t r = (color >> 16) & 0xff;
            uint32_t g = (color >> 8) & 0xff;
            uint32_t b = color & 0xff;

            // I really wish I would use a gaussian here but it just doesn't
            // look as good
            float factor = sun_visible_portion * 1000. / (distance_to_sun + 1.);
            // float factor = sun_visible_portion * halo_radius / pow((distance_to_sun + 1), 1.5);
            // float factor = sun_visible_portion * 1000 * exp(-1 * pow(distance_to_sun, 2) / 500);
            r = MIN(r + 40 * factor, 255);
            g = MIN(g + 20 * factor, 255);
            b = MIN(b + 20 * factor, 255);
            buffer[index] = MFB_RGB(r, g, b);
        }
    }
}

float perlin(const float* perlin_grad_x, const float* perlin_grad_y, uint32_t x, uint32_t y) {
    // Compute Perlin noise
    // Lattice points are set on a grid every PERLIN_GRID_SIZE

    // gradient grid corners
    // top-left
    uint32_t grid_x0 = x / PERLIN_GRID_SIZE;
    uint32_t grid_y0 = y / PERLIN_GRID_SIZE;
    // bottom right
    uint32_t grid_x1 = grid_x0 + 1;
    uint32_t grid_y1 = grid_y0 + 1;

    // distance to top-left corner, all normalized to [-1,1]
    float dx0 = (x % PERLIN_GRID_SIZE) * 1. / PERLIN_GRID_SIZE;
    float dy0 = (y % PERLIN_GRID_SIZE) * 1. / PERLIN_GRID_SIZE;
    // same for bottom-right corner
    float dx1 = dx0 - 1;
    float dy1 = dy0 - 1;

    uint32_t index00 = PERLIN_INDEX(grid_x0, grid_y0);
    uint32_t index01 = PERLIN_INDEX(grid_x0, grid_y1);
    uint32_t index10 = PERLIN_INDEX(grid_x1, grid_y0);
    uint32_t index11 = PERLIN_INDEX(grid_x1, grid_y1);

    float grad_x00 = perlin_grad_x[index00];
    float grad_x01 = perlin_grad_x[index01];
    float grad_x10 = perlin_grad_x[index10];
    float grad_x11 = perlin_grad_x[index11];
    float grad_y00 = perlin_grad_y[index00];
    float grad_y01 = perlin_grad_y[index01];
    float grad_y10 = perlin_grad_y[index10];
    float grad_y11 = perlin_grad_y[index11];

    float dot_gradient00 = scalar(dx0, dy0, grad_x00, grad_y00);
    float dot_gradient01 = scalar(dx0, dy1, grad_x01, grad_y01);
    float dot_gradient10 = scalar(dx1, dy0, grad_x10, grad_y10);
    float dot_gradient11 = scalar(dx1, dy1, grad_x11, grad_y11);

    // top-line
    float val0 = interpolate(dot_gradient00, dot_gradient10, dx0);
    // bottom-line
    float val1 = interpolate(dot_gradient01, dot_gradient11, dx0);
    // final value
    float val = interpolate(val0, val1, dy0);

    return val;
}

float scalar(float x0, float y0, float x1, float y1) {
    // Also called dot product
    return x0 * x1 + y0 * y1;
}

float interpolate(float val0, float val1, float w0) {
    if (w0 <= 0) return val0;
    if (w0 >= 1) return val1;
    // Source: https://fr.wikipedia.org/wiki/Bruit_de_Perlin#Pseudo-code
    // return val0 + (val1 - val0) * w0 * w0 * (3. - 2. * w0);
    // Source https://gpfault.net/posts/perlin-noise.txt.html
    return val0 + (val1 - val0) * w0 * w0 * w0 * (w0 * (w0 * 6 - 15) + 10);
}

void set_pixel(uint32_t* buffer, uint32_t x, uint32_t y, uint32_t color) {
    // TODO check 0 <= r,g,b < 256
    if (x < WINDOW_WIDTH && y < WINDOW_HEIGHT) {
        // ignore out-of-bounds pixels
        buffer[y * WINDOW_WIDTH + x] = color;
    }
}

float get_pixel_interpolated(float* image, uint32_t width, uint32_t height, float x, float y) {
    // Linear interpolation
    // uint32_t x0 = floor(x);
    uint32_t x0 = x;
    uint32_t x1 = x0 + 1;
    // uint32_t y0 = floor(y);
    uint32_t y0 = y;
    uint32_t y1 = y0 + 1;

    float val00 = image[y0 * width + x0];
    // return val00;// TODO the following is just too slow
    float val10 = x1 < width ? image[y0 * width + x1] : val00;
    float val01 = y1 < height ? image[y1 * width + x0] : val00;
    float val11 = x1 < width && y1 < height ? image[y1 * width + x1] : val00;

    // top line
    float val0 = (x1 - x) * val00 + (x - x0) * val10;
    // bottom line
    float val1 = (x1 - x) * val01 + (x - x0) * val11;
    // final value
    float val = (y1 - y) * val0 + (y - y0) * val1;
    return val;
}

void draw_rect_fill(uint32_t* buffer, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color) {
    for (uint32_t dx = 0; dx < width; dx++) {
        for (uint32_t dy = 0; dy < height; dy++) {
            set_pixel(buffer, x + dx, y + dy, color);
        }
    }
}

void draw_circle(uint32_t* buffer, float cx, float cy, float r, uint32_t color) {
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

void draw_circle_fill(uint32_t* buffer, float cx, float cy, float r, uint32_t color) {
    uint32_t x0 = MIN(MAX(cx - r, 0), WINDOW_WIDTH);
    uint32_t x1 = MIN(MAX(cx + r, 0), WINDOW_WIDTH);
    float r2 = r * r;
    for (uint32_t x = x0; x <= x1; x++) {
        float dx2 = (x - cx) * (x - cx);
        float dy = sqrtf(r2 - dx2);
        uint32_t y0 = MIN(MAX(cy - dy, 0), WINDOW_HEIGHT);
        uint32_t y1 = MIN(MAX(cy + dy, 0), WINDOW_HEIGHT);
        for (uint32_t y = y0; y < y1; y++) {
            set_pixel(buffer, x, y, color);
        }
    }
}
