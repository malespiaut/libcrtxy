/*
  thicktest.c

  Non-interactive check that XY_draw_line() draws a thick line as that
  many screen pixels across. Exits non-zero on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>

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

int
main(void)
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
  return fails != 0;
}
