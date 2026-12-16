/*
  linetest.c

  Non-interactive check of XY_lines_intersect().
  Exits non-zero on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>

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

int
main(void)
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
  return fails != 0;
}
