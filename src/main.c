#include "MiniFB_enums.h"
#include "MiniFB_macros.h"
#include <MiniFB.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#define WINDOW_WIDTH 800
#define WINDOW_HEIGHT 600

void log_info(char *msg);
void log_error(char *msg);
void draw(uint32_t *buffer);
void set_pixel(uint32_t *buffer, uint32_t x, uint32_t y, uint32_t color);
void draw_circle(uint32_t *buffer, float cx, float cy, float r, uint32_t color);

int main() {
  // Init window
  struct mfb_window *window =
      mfb_open_ex("earthrise", WINDOW_WIDTH, WINDOW_HEIGHT, MFB_WF_RESIZABLE);
  if (!window) {
    log_error("Can't create window");
    return 1;
  }

  uint32_t buffer[WINDOW_WIDTH * WINDOW_HEIGHT] = {0};

  // Infinite loop
  while (mfb_wait_sync(window)) {
    // Update buffer
    draw(buffer);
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
  return 0;
}

void log_info(char *msg) { printf("INFO %s\n", msg); }
void log_error(char *msg) { printf("ERROR %s\n", msg); }

void draw(uint32_t *buffer) {
  for (uint32_t x = 0; x < WINDOW_WIDTH; x++) {
    for (uint32_t y = 0; y < WINDOW_HEIGHT; y++) {
      // dégradé sympa
      uint32_t value = (uint32_t)(256 * x * y / (WINDOW_HEIGHT * WINDOW_WIDTH));
      set_pixel(buffer, x, y, MFB_RGB(255 - value, value, value));
      // cercle
      draw_circle(buffer, WINDOW_WIDTH * 0.5, WINDOW_HEIGHT * 0.5, 50.,
                  MFB_RGB(150, 20, 70));
    }
  }
}

void set_pixel(uint32_t *buffer, uint32_t x, uint32_t y, uint32_t color) {
  // TODO check 0 <= r,g,b < 256
  if (x < WINDOW_WIDTH && y < WINDOW_HEIGHT) {
    // ignore out-of-bounds pixels
    buffer[y * WINDOW_WIDTH + x] = color;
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
