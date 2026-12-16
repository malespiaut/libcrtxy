/*
  linetest.c

  Checks XY_lines_intersect(), then shows it in a window.
  Exits non-zero on failure; --check runs only the checks.

  The window shows a fixed white segment and a second segment you move,
  coloured by the XY_intersection result, with a cross at the intersection.
  Keys: arrows move, R/T rotate, P collapses to a point and back,
  E snaps an end onto the fixed segment's end-point, Escape quits.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>
#include <string.h>

static int
check(char const* name, XY_line l1, XY_line l2, bool want, i32 want_x, i32 want_y)
{
  i32 x = 0;
  i32 y = 0;
  XY_intersection res = XY_INTERSECTION_NONE;
  bool got = XY_lines_intersect(l1, l2, &x, &y, &res);
  XY_intersection want_res = want ? XY_INTERSECTION_INTERSECTING : XY_INTERSECTION_NONE;
  if (got != want || res != want_res || (want && (x != want_x || y != want_y)))
  {
    printf("%s: got %d (res %d) at (%d,%d), want %d at (%d,%d)\n", name, got, res, x, y, want, want_x, want_y);
    return 1;
  }
  return 0;
}

static int
run_checks(void)
{
  i32 const one = XY_FIXED_ONE;
  XY_line seg = {.x1 = 0, .y1 = 10 * one, .x2 = 20 * one, .y2 = 10 * one};
  XY_line mid = {.x1 = 10 * one, .y1 = 10 * one, .x2 = 10 * one, .y2 = 10 * one};
  XY_line off = {.x1 = 10 * one, .y1 = 11 * one, .x2 = 10 * one, .y2 = 11 * one};
  XY_line past = {.x1 = 30 * one, .y1 = 10 * one, .x2 = 30 * one, .y2 = 10 * one};
  int fails = 0;

  fails += check("point on segment", mid, seg, true, 10 * one, 10 * one);
  fails += check("segment on point", seg, mid, true, 10 * one, 10 * one);
  fails += check("point off segment", off, seg, false, 0, 0);
  fails += check("point past segment end", past, seg, false, 0, 0);
  fails += check("equal points", mid, mid, true, 10 * one, 10 * one);
  fails += check("different points", mid, off, false, 0, 0);

  i32 x = 0;
  i32 y = 0;
  XY_intersection result = XY_INTERSECTION_NONE;
  XY_line a = {.x1 = 0, .y1 = 0, .x2 = 10 * one, .y2 = 0};
  XY_line b = {.x1 = 10 * one, .y1 = 0, .x2 = 10 * one, .y2 = 10 * one};
  bool got = XY_lines_intersect(a, b, &x, &y, &result);
  if (!got || result != XY_INTERSECTION_ENDPOINT || x != 10 * one || y != 0)
  {
    printf("shared end-point: got %d result %d at (%d,%d)\n", got, result, x, y);
    fails++;
  }

  XY_line c = {.x1 = 5 * one, .y1 = -5 * one, .x2 = 5 * one, .y2 = 5 * one};
  got = XY_lines_intersect(a, c, &x, &y, &result);
  if (!got || result != XY_INTERSECTION_INTERSECTING || x != 5 * one || y != 0)
  {
    printf("crossing: got %d result %d at (%d,%d)\n", got, result, x, y);
    fails++;
  }

  printf("%s (%d failures)\n", fails ? "FAIL" : "OK", fails);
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
  SDL_Event event = {};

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

  if (!XY_init(&opts, 32 << XY_FIXED_SHIFT, 24 << XY_FIXED_SHIFT))
  {
    fprintf(stderr, "Error initializing libcrtxy: %s\n", XY_errstr());
    XY_print_options(stderr, opts);
    return 1;
  }

  XY_set_background(XY_setcolor(0x00, 0x00, 0x00, 0xff), NULL, 0, 0, 0, 0);

  XY_color const white = XY_setcolor(0xff, 0xff, 0xff, 0xff);
  /* Indexed by XY_intersection */
  char const* const names[] = {"NONE", "INTERSECTING", "PARALLEL", "COINCIDENT", "ENDPOINT"};
  char const* const colnames[] = {"grey", "green", "blue", "magenta", "yellow"};
  XY_color const colors[] = {
    XY_setcolor(0x80, 0x80, 0x80, 0xff),
    XY_setcolor(0x00, 0xff, 0x00, 0xff),
    XY_setcolor(0x40, 0x80, 0xff, 0xff),
    XY_setcolor(0xff, 0x00, 0xff, 0xff),
    XY_setcolor(0xff, 0xff, 0x00, 0xff),
  };

  printf("\nFixed segment: white. Moving segment colour = result:\n");
  for (int i = 0; i < 5; i++)
  {
    printf("  %-8s %s\n", colnames[i], names[i]);
  }
  printf("Keys: arrows move, R/T rotate, P point on/off, E snap to the fixed end-point, Escape quits.\n\n");

  i32 const one = XY_FIXED_ONE;
  XY_line const fixed = {.x1 = 6 * one, .y1 = 12 * one, .x2 = 26 * one, .y2 = 12 * one};
  i32 cx = 16 * one;
  i32 cy = 8 * one;
  int angle = 60;
  bool point = false;
  XY_intersection shown = XY_INTERSECTION_NONE;
  bool first = true;
  bool done = false;

  do
  {
    XY_start_frame(30);

    i32 dx = point ? 0 : XY_cos(angle) * 5;
    i32 dy = point ? 0 : -XY_sin(angle) * 5;
    XY_line moving = {.x1 = cx - dx, .y1 = cy - dy, .x2 = cx + dx, .y2 = cy + dy};
    i32 ix = 0;
    i32 iy = 0;
    XY_intersection res = XY_INTERSECTION_NONE;
    bool hit = XY_lines_intersect(fixed, moving, &ix, &iy, &res);

    if (first || res != shown)
    {
      printf("%s\n", names[res]);
      shown = res;
      first = false;
    }

    XY_draw_line(fixed.x1, fixed.y1, fixed.x2, fixed.y2, white, XY_THIN);
    XY_draw_line(moving.x1, moving.y1, moving.x2, moving.y2, colors[res], 3 * XY_THIN);
    if (hit)
    {
      XY_draw_line(ix - one / 2, iy - one / 2, ix + one / 2, iy + one / 2, white, XY_THIN);
      XY_draw_line(ix - one / 2, iy + one / 2, ix + one / 2, iy - one / 2, white, XY_THIN);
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
        else if (key == SDLK_LEFT)
        {
          cx -= one / 2;
        }
        else if (key == SDLK_RIGHT)
        {
          cx += one / 2;
        }
        else if (key == SDLK_UP)
        {
          cy -= one / 2;
        }
        else if (key == SDLK_DOWN)
        {
          cy += one / 2;
        }
        else if (key == SDLK_r)
        {
          angle = (angle + 15) % 360;
        }
        else if (key == SDLK_t)
        {
          angle = (angle + 345) % 360;
        }
        else if (key == SDLK_p)
        {
          point = !point;
        }
        else if (key == SDLK_e)
        {
          /* Moving's first end is centre - d, so this lands it exactly on fixed's second end */
          cx = fixed.x2 + dx;
          cy = fixed.y2 + dy;
        }
      }
    }
  } while (!done);

  XY_quit();

  return 0;
}
