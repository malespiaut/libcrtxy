/*
  scaletest.c

  Checks of the bitmap scalers: scale_surf_fast() and scale_surf_best()
  reject a NULL source and non-positive sizes, and best-quality upscaling
  interpolates between neighbouring pixels and keeps solid colours unchanged.
  Exits non-zero on failure.

  Then opens a window showing a 4x3 coloured checkerboard stretched to the
  window by XY_set_background(..., XY_SCALE_STRETCH), with a rotating line
  on top. Scaling is picked at XY_init() so it can't change at runtime:
  compare CRTXY_SCALING=fast ./scaletest (blocky) with
  CRTXY_SCALING=best ./scaletest (blended). Escape quits.

  ./scaletest --check runs only the checks, without a window.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>
#include <string.h>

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

static int
show(int argc, char* argv[])
{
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

  printf("Scaling: %s. Run with CRTXY_SCALING=fast or CRTXY_SCALING=best to compare. Escape quits.\n", opts.scaling == XY_OPT_SCALE_BEST ? "best" : "fast");

  XY_bitmap bkgd = {};
  bkgd.surf = SDL_CreateRGBSurface(SDL_SWSURFACE, 4, 3, 32, 0xFF0000, 0x00FF00, 0x0000FF, 0xFF000000);
  if (bkgd.surf == NULL)
  {
    fprintf(stderr, "Can't create surface: %s\n", SDL_GetError());
    XY_quit();
    return 1;
  }
  const u32 colors[] = {0xFF000000, 0xFFFF4040, 0xFF40FF40, 0xFF4040FF, 0xFFFFFFFF};
  for (int y = 0; y < bkgd.surf->h; y++)
  {
    for (int x = 0; x < bkgd.surf->w; x++)
    {
      u32* row = (u32*)((u8*)bkgd.surf->pixels + y * bkgd.surf->pitch);
      row[x] = colors[(x + y * bkgd.surf->w) % 5];
    }
  }

  bool ok = XY_set_background(XY_setcolor(0x00, 0x00, 0x00, 0x00), &bkgd, 0, 0, XY_POS_LEFT | XY_POS_TOP, XY_SCALE_STRETCH);
  SDL_FreeSurface(bkgd.surf);
  if (!ok)
  {
    fprintf(stderr, "Error setting background: %s\n", XY_errstr());
    XY_quit();
    return 1;
  }

  XY_color white = XY_setcolor(0xFF, 0xFF, 0xFF, 0xFF);
  int a = 0;
  bool done = false;
  while (!done)
  {
    XY_start_frame(30);

    i32 cx = 16 << XY_FIXED_SHIFT;
    i32 cy = 12 << XY_FIXED_SHIFT;
    XY_draw_line(cx - XY_cos(a) * 10, cy + XY_sin(a) * 10, cx + XY_cos(a) * 10, cy - XY_sin(a) * 10, white, XY_THIN);
    XY_draw_line(cx - XY_cos(a + 90) * 10, cy + XY_sin(a + 90) * 10, cx + XY_cos(a + 90) * 10, cy - XY_sin(a + 90) * 10, white, XY_THIN);

    XY_end_frame(true);

    SDL_Event event = {};
    while (SDL_PollEvent(&event))
    {
      if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE))
      {
        done = true;
      }
    }

    a = (a + 2) % 360;
  }

  XY_quit();
  return 0;
}

int
main(int argc, char* argv[])
{
  bool check_only = argc > 1 && strcmp(argv[1], "--check") == 0;

  int fails = test_validation(scale_surf_fast) + test_validation(scale_surf_best) + test_bilinear();
  printf("%s (%d failures)\n", fails ? "FAIL" : "OK", fails);
  if (fails != 0 || check_only)
  {
    return fails != 0;
  }
  return show(argc, argv);
}
