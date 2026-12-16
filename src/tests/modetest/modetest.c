/*
  modetest.c

  Checks that XY_closest_mode() picks the nearest fullscreen mode, then
  opens a display with the usual libcrtxy options (fullscreen only when
  asked for, e.g. --crtxy-fullscreen or CRTXY_FULLSCREEN). Prints the
  modes SDL_ListModes() reports, the one picked for the requested size,
  and the screen size obtained; draws a frame outline and both diagonals
  across the whole screen. Escape or closing the window quits.
  --check runs only the checks. Exits non-zero on failure.
*/

#include "types.h"
#include <crtxy.h>

#include <stdio.h>
#include <string.h>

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

static int
run_checks(void)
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

static void
print_modes(XY_options opts)
{
  SDL_Rect** modes = SDL_ListModes(NULL, SDL_SWSURFACE | SDL_FULLSCREEN);
  if (modes == NULL)
  {
    printf("SDL_ListModes: no fullscreen modes\n");
  }
  else if (modes == (SDL_Rect**)-1)
  {
    printf("SDL_ListModes: any size\n");
  }
  else
  {
    printf("SDL_ListModes:\n");
    for (int i = 0; modes[i] != NULL; i++)
    {
      printf("  %dx%d\n", modes[i]->w, modes[i]->h);
    }
  }

  int w = opts.displayw;
  int h = opts.displayh;
  XY_closest_mode(modes, &w, &h);
  printf("Requested %dx%d, closest fullscreen mode %dx%d\n", opts.displayw, opts.displayh, w, h);
}

int
main(int argc, char* argv[])
{
  if (argc > 1 && strcmp(argv[1], "--check") == 0)
  {
    return run_checks();
  }
  if (run_checks() != 0)
  {
    return 1;
  }

  XY_options opts = {};
  SDL_Event event = {};

  XY_default_options(&opts);
  if (!XY_load_options(&opts) || !XY_parse_envvars(&opts))
  {
    fprintf(stderr, "Error loading libcrtxy options: %s\n", XY_errstr());
    return 1;
  }

  int ret = XY_parse_options(&argc, argv, &opts);
  if (ret != 0)
  {
    fprintf(stderr, "Error setting libcrtxy options: %s\n", XY_errstr());
    fprintf(stderr, "Failed on %s\n", argv[ret]);
    return 1;
  }

  i32 canvasw = 32 << XY_FIXED_SHIFT;
  i32 canvash = 24 << XY_FIXED_SHIFT;
  if (!XY_init(&opts, canvasw, canvash))
  {
    fprintf(stderr, "Error initializing libcrtxy: %s\n", XY_errstr());
    return 1;
  }

  print_modes(opts);
  int sw = XY_get_screenw();
  int sh = XY_get_screenh();
  printf("Screen obtained: %dx%d\n", sw, sh);
  printf("Escape: quit\n");

  /* Last pixel column and row, so the right and bottom edges stay on screen. */
  i32 right = XY_screenx_to_canvasx(sw - 1);
  i32 bottom = XY_screeny_to_canvasy(sh - 1);
  XY_color green = XY_setcolor(0x00, 0xff, 0x00, 0xff);

  bool done = false;
  while (!done)
  {
    XY_start_frame(10);

    XY_draw_line(0, 0, right, 0, green, XY_THIN);
    XY_draw_line(right, 0, right, bottom, green, XY_THIN);
    XY_draw_line(right, bottom, 0, bottom, green, XY_THIN);
    XY_draw_line(0, bottom, 0, 0, green, XY_THIN);
    XY_draw_line(0, 0, right, bottom, green, XY_THIN);
    XY_draw_line(right, 0, 0, bottom, green, XY_THIN);

    XY_end_frame(true);

    while (SDL_PollEvent(&event))
    {
      if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE))
      {
        done = true;
      }
    }
  }

  XY_quit();

  return 0;
}
