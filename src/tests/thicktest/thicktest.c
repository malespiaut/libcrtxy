/*
  thicktest.c

  Checks that XY_draw_line() draws a thick line as that many screen
  pixels across, then shows it: six spokes through the centre, 30 degrees
  apart, slowly rotating so every angle is seen. Five are 1, 2, 3, 5 and
  8 pixels thick; the white one is adjustable.

  Keys: Up/Down grow/shrink the white spoke by half a pixel, Space pauses
  the rotation, Escape quits. With --check, only runs the checks (no
  window). Exits non-zero on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>
#include <string.h>

/* Library internals, not in crtxy.h. */
extern SDL_Surface* XY_screen;
extern i32 XY_canvasw;
extern i32 XY_canvash;
extern bool XY_antialias;
extern void (*putpixel)(SDL_Surface*, int, int, uint32_t, i32 alph, uint16_t* gamma_s2l, uint8_t* gamma_l2s);
void putpixel_32(SDL_Surface* surface, int x, int y, uint32_t pixel, i32 alph, uint16_t* gamma_s2l, uint8_t* gamma_l2s);

static int
lit(int x, int y)
{
  return ((u32*)XY_screen->pixels)[y * (XY_screen->pitch / 4) + x] != 0;
}

static int
check(bool horizontal, i32 thickness, int want)
{
  SDL_FillRect(XY_screen, NULL, 0);
  i32 a = 2 << XY_FIXED_SHIFT;
  i32 b = 17 << XY_FIXED_SHIFT;
  i32 mid = 10 << XY_FIXED_SHIFT;
  if (horizontal)
  {
    XY_draw_line(a, mid, b, mid, 0xFFFFFFFF, thickness);
  }
  else
  {
    XY_draw_line(mid, a, mid, b, 0xFFFFFFFF, thickness);
  }

  /* Pixels lit across the line, through its middle. */
  int got = 0;
  for (int i = 0; i < XY_screen->w; i++)
  {
    got += horizontal ? lit(10, i) : lit(i, 10);
  }

  if (got != want)
  {
    printf("FAIL: %s thickness %d: %d pixels across, want %d\n", horizontal ? "horizontal" : "vertical", thickness, got, want);
    return 1;
  }
  return 0;
}

static int
run_checks(void)
{
  XY_screen = SDL_CreateRGBSurface(SDL_SWSURFACE, 20, 20, 32, 0xFF0000, 0xFF00, 0xFF, 0);
  if (XY_screen == NULL)
  {
    printf("FAIL: can't create surface: %s\n", SDL_GetError());
    return 1;
  }
  XY_canvasw = 20 << XY_FIXED_SHIFT;
  XY_canvash = 20 << XY_FIXED_SHIFT;
  XY_antialias = false;
  putpixel = putpixel_32;

  int fails = 0;
  for (int h = 0; h < 2; h++)
  {
    fails += check(h, XY_THIN, 1);
    fails += check(h, XY_THIN + XY_FIXED_HALF, 1);
    fails += check(h, 2 * XY_FIXED_ONE, 2);
    fails += check(h, 5 * XY_FIXED_ONE, 5);
  }

  SDL_FreeSurface(XY_screen);
  printf("%s (%d thickness checks failed)\n", fails ? "FAIL" : "OK", fails);
  return fails;
}

int
main(int argc, char* argv[])
{
  bool check_only = false;
  for (int i = 1; i < argc; i++)
  {
    check_only = check_only || strcmp(argv[i], "--check") == 0;
  }

  if (run_checks() != 0)
  {
    return 1;
  }
  if (check_only)
  {
    return 0;
  }

  XY_options opts = {};
  XY_default_options(&opts);
  if (!XY_load_options(&opts) || !XY_parse_envvars(&opts))
  {
    return 1;
  }
  int ret = XY_parse_options(&argc, argv, &opts);
  if (ret != 0)
  {
    fprintf(stderr, "Error setting libcrtxy options: %s\n", XY_errstr());
    fprintf(stderr, "Failed on %s\n", argv[ret]);
    return 1;
  }

  if (!XY_init(&opts, 32 << XY_FIXED_SHIFT, 24 << XY_FIXED_SHIFT))
  {
    fprintf(stderr, "Error initializing libcrtxy: %s\n", XY_errstr());
    return 1;
  }

  printf("Up/Down: grow/shrink the white spoke, Space: pause rotation, Escape: quit\n");

  XY_color colors[5] = {XY_setcolor(0xFF, 0x40, 0x40, 0xFF), XY_setcolor(0xFF, 0xC0, 0x40, 0xFF), XY_setcolor(0x40, 0xFF, 0x40, 0xFF), XY_setcolor(0x40, 0xC0, 0xFF, 0xFF), XY_setcolor(0xC0, 0x60, 0xFF, 0xFF)};
  i32 thicknesses[5] = {XY_THIN, 2 * XY_FIXED_ONE, 3 * XY_FIXED_ONE, 5 * XY_FIXED_ONE, 8 * XY_FIXED_ONE};
  XY_color white = XY_setcolor(0xFF, 0xFF, 0xFF, 0xFF);
  i32 adjustable = 4 * XY_FIXED_ONE;
  i32 radius = 11;
  i32 cx = 16 << XY_FIXED_SHIFT;
  i32 cy = 12 << XY_FIXED_SHIFT;
  int angle = 0;
  bool paused = false;
  bool done = false;
  SDL_Event event = {};

  while (!done)
  {
    XY_start_frame(30);

    for (int k = 0; k < 6; k++)
    {
      int a = angle + k * 30;
      i32 dx = XY_cos(a) * radius;
      i32 dy = -XY_sin(a) * radius;
      XY_draw_line(cx - dx, cy - dy, cx + dx, cy + dy, k < 5 ? colors[k] : white, k < 5 ? thicknesses[k] : adjustable);
    }

    XY_end_frame(true);

    while (SDL_PollEvent(&event))
    {
      if (event.type == SDL_QUIT)
      {
        done = true;
      }
      else if (event.type == SDL_KEYDOWN)
      {
        SDLKey key = event.key.keysym.sym;
        if (key == SDLK_ESCAPE)
        {
          done = true;
        }
        else if (key == SDLK_SPACE)
        {
          paused = !paused;
        }
        else if (key == SDLK_UP && adjustable < 32 * XY_FIXED_ONE)
        {
          adjustable += XY_FIXED_HALF;
          printf("White spoke: %d.%d pixels\n", adjustable >> XY_FIXED_SHIFT, adjustable & XY_FIXED_HALF ? 5 : 0);
        }
        else if (key == SDLK_DOWN && adjustable > XY_THIN)
        {
          adjustable -= XY_FIXED_HALF;
          printf("White spoke: %d.%d pixels\n", adjustable >> XY_FIXED_SHIFT, adjustable & XY_FIXED_HALF ? 5 : 0);
        }
      }
    }

    if (!paused)
    {
      angle = (angle + 1) % 360;
    }
  }

  XY_quit();

  return 0;
}
