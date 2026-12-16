/*
  linetest.c

  Non-interactive check of XY_lines_intersect().
  Exits non-zero on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>

int
main(void)
{
  int fails = 0;
  i32 x = 0;
  i32 y = 0;
  XY_intersection result = XY_INTERSECTION_NONE;

  XY_line a = {.x1 = 0, .y1 = 0, .x2 = 10 * XY_FIXED_ONE, .y2 = 0};
  XY_line b = {.x1 = 10 * XY_FIXED_ONE, .y1 = 0, .x2 = 10 * XY_FIXED_ONE, .y2 = 10 * XY_FIXED_ONE};
  bool got = XY_lines_intersect(a, b, &x, &y, &result);
  if (!got || result != XY_INTERSECTION_ENDPOINT || x != 10 * XY_FIXED_ONE || y != 0)
  {
    printf("shared end-point: got %d result %d at (%d,%d)\n", got, result, x, y);
    fails++;
  }

  XY_line c = {.x1 = 5 * XY_FIXED_ONE, .y1 = -5 * XY_FIXED_ONE, .x2 = 5 * XY_FIXED_ONE, .y2 = 5 * XY_FIXED_ONE};
  got = XY_lines_intersect(a, c, &x, &y, &result);
  if (!got || result != XY_INTERSECTION_INTERSECTING || x != 5 * XY_FIXED_ONE || y != 0)
  {
    printf("crossing: got %d result %d at (%d,%d)\n", got, result, x, y);
    fails++;
  }

  printf("%s (%d failures)\n", fails ? "FAIL" : "OK", fails);
  return fails != 0;
}
