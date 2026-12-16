/*
  trigtest.c

  Non-interactive check of XY_cos()/XY_sin() against libm.
  Exits non-zero on failure.
*/

#include <crtxy.h>
#include <math.h>
#include <stdio.h>

int
main(void)
{
  int fails = 0;

  XY_trig_init();

  for (int d = -720; d <= 720; ++d)
  {
    XY_fixed want = (XY_fixed)lround(cos(d * M_PI / 180.0) * XY_FIXED_ONE);
    XY_fixed got = XY_cos(d);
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

  printf("%s (%d failures)\n", fails ? "FAIL" : "OK", fails);
  return fails != 0;
}
