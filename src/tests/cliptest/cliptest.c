/*
  cliptest.c

  Check of XY_clip(), the segment clipper used by the line drawer, then a
  window showing it at work. Exits non-zero on failure.

  The window shows a slowly rotating fan of lines through the centre
  (green) and four diagonals cutting the corners (yellow), all extending
  far off screen in every direction; they must still reach the edges
  cleanly. Antialiasing is forced off, since only the Bresenham drawer
  clips.

  Keys: Up/Down double/halve the line length, Escape quits.
  --check runs only the checks, without a window.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>
#include <string.h>

/* Library internal, not in crtxy.h. */
bool XY_clip(i32* x1, i32* y1, i32* x2, i32* y2, i32 xmin, i32 ymin, i32 xmax, i32 ymax);

#define F(n) ((n) * XY_FIXED_ONE)

static int fails = 0;

static void
check(const char* name, i32 x1, i32 y1, i32 x2, i32 y2, bool want_ok, i32 wx1, i32 wy1, i32 wx2, i32 wy2)
{
  bool ok = XY_clip(&x1, &y1, &x2, &y2, F(0), F(0), F(99), F(49));
  if (ok != want_ok || (ok && (x1 != wx1 || y1 != wy1 || x2 != wx2 || y2 != wy2)))
  {
    printf("FAIL %s: got %d (%d,%d)-(%d,%d)\n", name, ok, x1, y1, x2, y2);
    fails++;
  }
}

static int
run_checks(void)
{
  check("inside", F(10), F(10), F(90), F(40), true, F(10), F(10), F(90), F(40));
  check("on edges", F(0), F(0), F(99), F(49), true, F(0), F(0), F(99), F(49));
  check("left of", F(-50), F(0), F(-1), F(49), false, 0, 0, 0, 0);
  check("below", F(0), F(60), F(99), F(1000), false, 0, 0, 0, 0);
  check("corner miss", F(-10), F(40), F(10), F(60), false, 0, 0, 0, 0);
  check("horizontal crossing", F(-100), F(20), F(200), F(20), true, F(0), F(20), F(99), F(20));
  check("vertical crossing", F(30), F(500), F(30), F(-500), true, F(30), F(49), F(30), F(0));
  check("diagonal from outside", F(-10), F(-10), F(20), F(20), true, F(0), F(0), F(20), F(20));
  check("both ends cut", F(-20), F(-10), F(180), F(90), true, F(0), F(0), F(98), F(49));

  printf("%s (%d clip cases wrong)\n", fails ? "FAIL" : "OK", fails);
  return fails;
}

/* Line through canvas point (mx,my) along fixed-point unit vector (ux,uy), len canvas units each way. */
static void
long_line(i32 mx, i32 my, i32 ux, i32 uy, i32 len, XY_color color)
{
  XY_draw_line(mx - ux * len, my - uy * len, mx + ux * len, my + uy * len, color, XY_THIN);
}

int
main(int argc, char* argv[])
{
  XY_options opts = {};
  SDL_Event event = {};

  bool check_only = false;
  for (int i = 1; i < argc; i++)
  {
    if (strcmp(argv[i], "--check") == 0)
    {
      check_only = true;
    }
  }

  if (run_checks() != 0)
  {
    return 1;
  }
  if (check_only)
  {
    return 0;
  }

  XY_default_options(&opts);

  int ret = XY_load_options(&opts);
  if (!ret)
  {
    return 1;
  }

  ret = XY_parse_envvars(&opts);
  if (!ret)
  {
    return 1;
  }

  ret = XY_parse_options(&argc, argv, &opts);
  if (ret != 0)
  {
    fprintf(stderr, "Error setting libcrtxy options: %s\n", XY_errstr());
    fprintf(stderr, "Failed on %s\n", argv[ret]);
    return 1;
  }

  /* Only the non-antialiased (Bresenham) drawer clips. */
  opts.antialias = false;

  if (!XY_init(&opts, 32 << XY_FIXED_SHIFT, 24 << XY_FIXED_SHIFT))
  {
    fprintf(stderr, "Error initializing libcrtxy: %s\n", XY_errstr());
    XY_print_options(stderr, opts);
    return 1;
  }

  XY_color black = XY_setcolor(0x00, 0x00, 0x00, 0xff);
  XY_color green = XY_setcolor(0x00, 0xff, 0x80, 0xff);
  XY_color yellow = XY_setcolor(0xff, 0xff, 0x00, 0xff);

  XY_set_background(black, NULL, 0, 0, 0, 0);

  printf("Up/Down: double/halve line length, Escape: quit\n");

  i32 len = 64;
  int angle = 0;
  bool done = false;

  do
  {
    XY_start_frame(30);

    for (int a = 0; a < 180; a = a + 15)
    {
      long_line(F(16), F(12), XY_cos(angle + a), -XY_sin(angle + a), len, green);
    }

    for (int sx = -1; sx <= 1; sx = sx + 2)
    {
      for (int sy = -1; sy <= 1; sy = sy + 2)
      {
        /* Diagonal through the point 2 units in from each corner. */
        long_line(F(16) + sx * F(14), F(12) + sy * F(10), XY_cos(45), -sx * sy * XY_sin(45), len, yellow);
      }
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
        if (event.key.keysym.sym == SDLK_ESCAPE)
        {
          done = true;
        }
        /* Far ends stay under 16384 screen pixels so the drawer's fixed-point screen coordinates can't overflow. */
        else if (event.key.keysym.sym == SDLK_UP && len * 2 * XY_get_screenw() / 32 < 16384)
        {
          len = len * 2;
          printf("Line length: %d canvas units each way\n", len);
        }
        else if (event.key.keysym.sym == SDLK_DOWN && len > 1)
        {
          len = len / 2;
          printf("Line length: %d canvas units each way\n", len);
        }
      }
    }

    angle = (angle + 1) % 360;
  } while (!done);

  XY_quit();

  return 0;
}
