/*
  trigtest.c

  Check of XY_cos()/XY_sin() against libm and of XY_rotate_lines().
  Exits non-zero on failure; with --check, exits right after the checks.

  Otherwise opens a window: a white circle built from XY_cos()/XY_sin()
  points, a green arrow rotated each frame with XY_rotate_lines() around
  the centre, and a red dot at the same angle placed with XY_cos()/XY_sin().
  The dot must stay on the arrow tip; positive speed = counter-clockwise.

  Keys: Left/Right change rotation speed (negative = clockwise),
  Space stops, Escape quits.
*/

#include <crtxy.h>

#include "types.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int
run_checks(void)
{
  int fails = 0;

  XY_trig_init();

  for (int d = -720; d <= 720; ++d)
  {
    i32 want = (i32)lround(cos(d * M_PI / 180.0) * XY_FIXED_ONE);
    i32 got = XY_cos(d);
    if (got != want)
    {
      printf("XY_cos(%d) = %d, want %d\n", d, got, want);
      fails++;
    }
  }

  if (XY_sin(90) != XY_FIXED_ONE)
  {
    printf("XY_sin(90) = %d, want %d\n", XY_sin(90), XY_FIXED_ONE);
    fails++;
  }

  XY_lines* lines = XY_new_lines();
  XY_add_line(lines, XY_FIXED_ONE, 0, 0, 0, 0, XY_FIXED_ONE);
  XY_rotate_lines(lines, 90);
  if (abs(lines->lines[0].x1) > 1 || abs(lines->lines[0].y1 + XY_FIXED_ONE) > 1)
  {
    printf("rotate 90: (%d,%d), want (0,%d)\n", lines->lines[0].x1, lines->lines[0].y1, -XY_FIXED_ONE);
    fails++;
  }
  XY_rotate_lines(lines, 270);
  if (abs(lines->lines[0].x1 - XY_FIXED_ONE) > 2 || abs(lines->lines[0].y1) > 2)
  {
    printf("rotate 360: (%d,%d), want (%d,0)\n", lines->lines[0].x1, lines->lines[0].y1, XY_FIXED_ONE);
    fails++;
  }
  XY_free_lines(lines);
  if (XY_rotate_lines(NULL, 90) || XY_errcode() != XY_ERR_LINES_INVALID)
  {
    printf("rotate NULL did not fail with XY_ERR_LINES_INVALID\n");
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

  printf("Left/Right: rotation speed, Space: stop, Escape: quit\n");

  XY_color black = XY_setcolor(0x00, 0x00, 0x00, 0xff);
  XY_color white = XY_setcolor(0xff, 0xff, 0xff, 0xff);
  XY_color green = XY_setcolor(0x00, 0xff, 0x00, 0xff);
  XY_color red = XY_setcolor(0xff, 0x00, 0x00, 0xff);

  XY_set_background(black, NULL, 0, 0, 0, 0);

  i32 cx = 16 << XY_FIXED_SHIFT;
  i32 cy = 12 << XY_FIXED_SHIFT;
  i32 radius = 10 << XY_FIXED_SHIFT;
  i32 head = 2 << XY_FIXED_SHIFT;

  /* Arrow along +x with its tip on the circle, so the tip tracks the red dot. */
  XY_lines* arrow = XY_new_lines();
  XY_add_line(arrow, -radius, 0, radius, 0, green, XY_THIN);
  XY_add_line(arrow, radius, 0, radius - head, -head / 2, green, XY_THIN);
  XY_add_line(arrow, radius, 0, radius - head, head / 2, green, XY_THIN);

  int angle = 0;
  int speed = 2;
  bool done = false;

  do
  {
    XY_start_frame(30);

    for (int a = 0; a < 360; a += 10)
    {
      i32 x1 = cx + XY_mult(XY_cos(a), radius);
      i32 y1 = cy - XY_mult(XY_sin(a), radius);
      i32 x2 = cx + XY_mult(XY_cos(a + 10), radius);
      i32 y2 = cy - XY_mult(XY_sin(a + 10), radius);
      XY_draw_line(x1, y1, x2, y2, white, XY_THIN);
    }

    XY_lines* shape = XY_duplicate_lines(arrow);
    XY_rotate_lines(shape, angle);
    XY_translate_lines(shape, cx, cy);
    XY_draw_lines(shape);
    XY_free_lines(shape);

    XY_draw_point(cx + XY_mult(XY_cos(angle), radius), cy - XY_mult(XY_sin(angle), radius), red, 3 * XY_THIN);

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
        else if (event.key.keysym.sym == SDLK_LEFT)
        {
          speed--;
        }
        else if (event.key.keysym.sym == SDLK_RIGHT)
        {
          speed++;
        }
        else if (event.key.keysym.sym == SDLK_SPACE)
        {
          speed = 0;
        }
      }
    }

    angle = (angle + speed) % 360;
  } while (!done);

  XY_free_lines(arrow);
  XY_quit();

  return 0;
}
