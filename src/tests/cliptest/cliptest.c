/*
  cliptest.c

  Non-interactive check of XY_clip(), the segment clipper used by the
  line drawer. Exits non-zero on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>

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

int
main(void)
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
  return fails != 0;
}
