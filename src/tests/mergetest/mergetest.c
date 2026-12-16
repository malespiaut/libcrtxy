/*
  mergetest.c

  Checks that dirty rectangle merging leaves no two rectangles
  overlapping and never loses a dirty pixel, then opens a window where
  rotating, drifting lines cross each other. Only dirty rectangles are
  updated after the first frame, so a merging bug shows as trails or
  unrefreshed patches. Exits non-zero on failure.

  --check  run the checks only, no window.
  R        toggle each line's bounding box (its dirty area) outline.
  Escape   quit.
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

static int
run_checks(void)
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
  return fails;
}

static void
draw_box(i32 x1, i32 y1, i32 x2, i32 y2, XY_color color)
{
  i32 l = x1 < x2 ? x1 : x2;
  i32 r = x1 < x2 ? x2 : x1;
  i32 t = y1 < y2 ? y1 : y2;
  i32 b = y1 < y2 ? y2 : y1;
  XY_draw_line(l, t, r, t, color, XY_THIN);
  XY_draw_line(r, t, r, b, color, XY_THIN);
  XY_draw_line(r, b, l, b, color, XY_THIN);
  XY_draw_line(l, b, l, t, color, XY_THIN);
}

int
main(int argc, char* argv[])
{
  if (argc > 1 && strcmp(argv[1], "--check") == 0)
  {
    return run_checks() != 0;
  }
  if (run_checks() != 0)
  {
    return 1;
  }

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

  printf("R: toggle dirty area outlines, Escape: quit\n");

  XY_color black = XY_setcolor(0x00, 0x00, 0x00, 0x00);
  XY_set_background(black, NULL, 0, 0, XY_POS_LEFT | XY_POS_TOP, XY_SCALE_STRETCH);

  XY_color box = XY_setcolor(0x40, 0x40, 0xff, 0x80);
  bool boxes = true;
  bool done = false;
  int t = 0;
  SDL_Event event = {};

  do
  {
    XY_start_frame(30);

    for (int i = 0; i < 5; i++)
    {
      /* Centers drift on Lissajous paths so the lines keep crossing. */
      i32 cx = (16 << XY_FIXED_SHIFT) + XY_cos(t * (i + 1) + i * 72) * 10;
      i32 cy = (12 << XY_FIXED_SHIFT) + XY_sin(t * (5 - i) + i * 40) * 7;
      int a = t * (i + 2) + i * 36;
      i32 x1 = cx + XY_cos(a) * 6;
      i32 y1 = cy - XY_sin(a) * 6;
      i32 x2 = cx - XY_cos(a) * 6;
      i32 y2 = cy + XY_sin(a) * 6;

      XY_color color = XY_setcolor(0xff - i * 40, 0x80 + i * 30, i * 60, 0xff);
      XY_draw_line(x1, y1, x2, y2, color, XY_THIN * 2);
      if (boxes)
      {
        draw_box(x1, y1, x2, y2, box);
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
        else if (event.key.keysym.sym == SDLK_r)
        {
          boxes = !boxes;
        }
      }
    }

    t = (t + 1) % 360;
  } while (!done);

  XY_quit();

  return 0;
}
