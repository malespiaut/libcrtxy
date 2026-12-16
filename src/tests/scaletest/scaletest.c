/*
  scaletest.c

  Non-interactive checks of the bitmap scalers: scale_surf_fast() and
  scale_surf_best() reject a NULL source and non-positive sizes, and
  best-quality upscaling interpolates between neighbouring pixels and keeps
  solid colours unchanged. Exits non-zero on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>

/* Library internals, not in crtxy.h. */
SDL_Surface* scale_surf_fast(SDL_Surface* orig, int new_w, int new_h);
SDL_Surface* scale_surf_best(SDL_Surface* orig, int new_w, int new_h);

static int
check(SDL_Surface* s, int x, int y, u32 want)
{
  u32 got = *(u32*)((u8*)s->pixels + y * s->pitch + x * 4);
  if (got != want)
  {
    printf("FAIL: pixel %d,%d is 0x%08x, want 0x%08x\n", x, y, got, want);
    return 1;
  }
  return 0;
}

static int
test_validation(SDL_Surface* (*scale)(SDL_Surface*, int, int))
{
  SDL_Surface* s = SDL_CreateRGBSurface(SDL_SWSURFACE, 4, 4, 16, 0xF800, 0x07E0, 0x001F, 0);
  if (s == NULL)
  {
    printf("FAIL: can't create surface: %s\n", SDL_GetError());
    return 1;
  }

  int fails = 0;
  if (scale(NULL, 2, 2) != NULL)
  {
    printf("FAIL: NULL source not rejected\n");
    fails++;
  }
  if (scale(s, 0, 2) != NULL || scale(s, 2, 0) != NULL || scale(s, -1, 2) != NULL)
  {
    printf("FAIL: non-positive size not rejected\n");
    fails++;
  }

  SDL_Surface* ok = scale(s, 2, 2);
  if (ok == NULL || ok->w != 2 || ok->h != 2)
  {
    printf("FAIL: valid scale failed\n");
    fails++;
  }

  SDL_FreeSurface(ok);
  SDL_FreeSurface(s);

  return fails;
}

static int
test_bilinear(void)
{
  SDL_Surface* src = SDL_CreateRGBSurface(SDL_SWSURFACE, 2, 1, 32, 0xFF0000, 0x00FF00, 0x0000FF, 0xFF000000);
  if (src == NULL)
  {
    printf("FAIL: can't create surface: %s\n", SDL_GetError());
    return 1;
  }

  int fails = 0;

  ((u32*)src->pixels)[0] = 0xFF000000;
  ((u32*)src->pixels)[1] = 0xFFFFFFFF;
  SDL_Surface* s = scale_surf_best(src, 4, 1);
  if (s == NULL)
  {
    printf("FAIL: scale_surf_best returned NULL\n");
    return 1;
  }
  fails += check(s, 0, 0, 0xFF000000);
  fails += check(s, 1, 0, 0xFF404040);
  fails += check(s, 2, 0, 0xFFBFBFBF);
  fails += check(s, 3, 0, 0xFFFFFFFF);
  SDL_FreeSurface(s);

  ((u32*)src->pixels)[0] = 0xFF123456;
  ((u32*)src->pixels)[1] = 0xFF123456;
  s = scale_surf_best(src, 5, 3);
  if (s == NULL)
  {
    printf("FAIL: scale_surf_best returned NULL\n");
    return 1;
  }
  for (int y = 0; y < s->h; y++)
  {
    for (int x = 0; x < s->w; x++)
    {
      fails += check(s, x, y, 0xFF123456);
    }
  }
  SDL_FreeSurface(s);

  SDL_FreeSurface(src);
  return fails;
}

int
main(void)
{
  int fails = test_validation(scale_surf_fast) + test_validation(scale_surf_best) + test_bilinear();
  printf("%s (%d failures)\n", fails ? "FAIL" : "OK", fails);
  return fails != 0;
}
