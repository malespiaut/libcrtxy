/*
  mergetest.c

  Non-interactive check that dirty rectangle merging leaves no two
  rectangles overlapping and never loses a dirty pixel. Exits non-zero
  on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>
#include <string.h>

/* Library internal, not in crtxy.h. */
void XY_merge_dirty_rects(SDL_Rect* rects, int* cnt);

static bool
covers(SDL_Rect* r, int x, int y)
{
  return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

static bool
overlap(SDL_Rect* a, SDL_Rect* b)
{
  return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h;
}

static int
check(const char* name, SDL_Rect* in, int n, int want)
{
  SDL_Rect out[8] = {};
  memcpy(out, in, sizeof(SDL_Rect) * n);
  int cnt = n;
  XY_merge_dirty_rects(out, &cnt);

  int fails = 0;
  if (cnt != want)
  {
    printf("FAIL %s: %d rects, want %d\n", name, cnt, want);
    fails++;
  }
  for (int i = 0; i < cnt; i++)
  {
    for (int j = i + 1; j < cnt; j++)
    {
      if (overlap(&out[i], &out[j]))
      {
        printf("FAIL %s: rects %d and %d overlap\n", name, i, j);
        fails++;
      }
    }
  }
  for (int y = 0; y < 64; y++)
  {
    for (int x = 0; x < 64; x++)
    {
      bool dirty = false;
      for (int i = 0; i < n; i++)
      {
        dirty = dirty || covers(&in[i], x, y);
      }
      bool kept = false;
      for (int i = 0; i < cnt; i++)
      {
        kept = kept || covers(&out[i], x, y);
      }
      if (dirty && !kept)
      {
        printf("FAIL %s: pixel %d,%d lost\n", name, x, y);
        return fails + 1;
      }
    }
  }
  return fails;
}

int
main(void)
{
  SDL_Rect three[] = {{0, 0, 10, 10}, {5, 5, 10, 10}, {8, 2, 10, 10}};
  SDL_Rect disjoint[] = {{0, 0, 5, 5}, {20, 20, 5, 5}};
  SDL_Rect chain[] = {{0, 0, 10, 10}, {20, 0, 10, 10}, {8, 0, 14, 10}};
  SDL_Rect onepixel[] = {{0, 0, 10, 10}, {9, 9, 10, 10}};

  int fails = 0;
  fails += check("three", three, 3, 1);
  fails += check("disjoint", disjoint, 2, 2);
  fails += check("chain", chain, 3, 1);
  fails += check("onepixel", onepixel, 2, 1);

  printf("%s (%d merge failures)\n", fails ? "FAIL" : "OK", fails);
  return fails != 0;
}
