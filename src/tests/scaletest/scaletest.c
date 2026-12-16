/*
  scaletest.c

  Non-interactive check that scale_surf_fast() rejects a NULL source
  and non-positive sizes. Exits non-zero on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>

/* Library internal, not in crtxy.h. */
SDL_Surface* scale_surf_fast(SDL_Surface* orig, int new_w, int new_h);

int
main(void)
{
  SDL_Surface* s = SDL_CreateRGBSurface(SDL_SWSURFACE, 4, 4, 16, 0xF800, 0x07E0, 0x001F, 0);
  if (s == NULL)
  {
    printf("FAIL: can't create surface: %s\n", SDL_GetError());
    return 1;
  }

  int fails = 0;
  if (scale_surf_fast(NULL, 2, 2) != NULL)
  {
    printf("FAIL: NULL source not rejected\n");
    fails++;
  }
  if (scale_surf_fast(s, 0, 2) != NULL || scale_surf_fast(s, 2, 0) != NULL || scale_surf_fast(s, -1, 2) != NULL)
  {
    printf("FAIL: non-positive size not rejected\n");
    fails++;
  }

  SDL_Surface* ok = scale_surf_fast(s, 2, 2);
  if (ok == NULL || ok->w != 2 || ok->h != 2)
  {
    printf("FAIL: valid scale failed\n");
    fails++;
  }

  SDL_FreeSurface(ok);
  SDL_FreeSurface(s);

  if (fails != 0)
  {
    return 1;
  }
  printf("OK\n");
  return 0;
}
