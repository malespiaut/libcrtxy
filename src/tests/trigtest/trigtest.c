/*
  trigtest.c

  Non-interactive check of XY_cos()/XY_sin() against libm.
  Exits non-zero on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int
main(void)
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
  return fails != 0;
}
