/*
  modetest.c

  Non-interactive check that XY_closest_mode() picks the nearest
  fullscreen mode. Exits non-zero on failure.
*/

#include <crtxy.h>

#include <stdio.h>

/* Library internal, not in crtxy.h. */
void XY_closest_mode(SDL_Rect** modes, int* w, int* h);

static int
check(SDL_Rect** modes, int w, int h, int want_w, int want_h)
{
  XY_closest_mode(modes, &w, &h);
  if (w != want_w || h != want_h)
  {
    printf("FAIL: got %dx%d, want %dx%d\n", w, h, want_w, want_h);
    return 1;
  }
  return 0;
}

int
main(void)
{
  SDL_Rect big = {.w = 1920, .h = 1080};
  SDL_Rect mid = {.w = 1024, .h = 768};
  SDL_Rect small = {.w = 640, .h = 480};
  SDL_Rect* modes[] = {&big, &mid, &small, NULL};

  int fails = 0;
  fails += check(modes, 1024, 768, 1024, 768);
  fails += check(modes, 320, 240, 640, 480);
  fails += check(modes, 1000, 700, 1024, 768);
  fails += check(modes, 4000, 3000, 1920, 1080);
  fails += check(NULL, 320, 240, 320, 240);
  fails += check((SDL_Rect**)-1, 320, 240, 320, 240);

  if (fails != 0)
  {
    return 1;
  }
  printf("OK\n");
  return 0;
}
