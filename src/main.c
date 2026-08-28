#include <stdio.h>
#include <MiniFB.h>

#define WIDTH 400
#define HEIGHT 200

int main() {
  struct mfb_window *window =
      mfb_open_ex("Titre", WIDTH, HEIGHT, MFB_WF_RESIZABLE);
  if (!window) {
    printf("ERROR can't create window");
    return 1;
  }

  while (mfb_wait_sync(window)) {
  }
  return 0;
}