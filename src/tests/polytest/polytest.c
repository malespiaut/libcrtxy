/*
  polytest.c

  Test app for CRT X-Y library (libcrtxy)
  http://libcrtxy.sf.net/

  Bill Kendrick <bill@newbreedsoftware.com>

  August 13, 2008 - August 17, 2008
*/

#include <crtxy.h>

typedef struct point_s
{
  bool alive;
  XY_fixed x;
  XY_fixed y;
} point_t;

#define MAX_POINTS 100

point_t points[MAX_POINTS];

void add_point(XY_fixed x, XY_fixed y);
bool handle_intersect(XY_lines* lines, XY_fixed x1, XY_fixed y1, XY_fixed* x2, XY_fixed* y2);

int
main(int argc, char* argv[])
{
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

  XY_color black = XY_setcolor(0x00, 0x00, 0x00, 0xff);
  XY_color white = XY_setcolor(0xff, 0xff, 0xff, 0xff);

  XY_set_background(black, NULL, 0, 0, 0, 0);

  for (int i = 0; i < MAX_POINTS; i++)
  {
    points[i].alive = false;
  }

  XY_lines* lines = XY_new_lines();

  XY_fixed new_line_x = 0;
  XY_fixed new_line_y = 0;
  bool click = false;
  int ticks = 0;
  int tick_speed = 1;

  bool done = false;

  do
  {
    XY_start_frame(10);

    for (int i = 0; i < MAX_POINTS; i++)
    {
      if (points[i].alive)
      {
        XY_draw_point(points[i].x, points[i].y, white, XY_THIN);
      }
    }

    XY_draw_lines(lines);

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
      }
      else if (event.type == SDL_MOUSEBUTTONDOWN)
      {
        if (event.button.button == 1)
        {
          XY_start_lines(lines);
          new_line_x = XY_screenx_to_canvasx(event.button.x);
          new_line_y = XY_screenx_to_canvasx(event.button.y);
          click = true;
          tick_speed = 10;
        }
        else
        {
          add_point(event.button.x, event.button.y);
        }
      }
      else if (event.type == SDL_MOUSEBUTTONUP)
      {
        click = false;
        if (tick_speed < 1000)
        {
          tick_speed = 1;
        }
      }
      else if (event.type == SDL_MOUSEMOTION && click)
      {
        XY_fixed x1 = new_line_x;
        XY_fixed y1 = new_line_y;

        XY_fixed x2 = XY_screenx_to_canvasx(event.button.x);
        XY_fixed y2 = XY_screenx_to_canvasx(event.button.y);

        XY_fixed dist = XY_sqrt(XY_mult(x2 - x1, x2 - x1) + XY_mult(y2 - y1, y2 - y1));

        if (dist > XY_FIXED_ONE)
        {
          if (handle_intersect(lines, x1, y1, &x2, &y2))
          {
            click = false;
            tick_speed = 1000;
            ticks = 1;
          }

          XY_add_line(lines, x1, y1, x2, y2, white, XY_THIN);

          new_line_x = x2;
          new_line_y = y2;
        }
      }
    }

    if (lines->count > 0)
    {
      if ((ticks % tick_speed) == 0)
      {
        lines->count--;
        if (lines->count > 0)
        {
          memcpy(&lines->lines[0], &lines->lines[1], sizeof(XY_line) * lines->count);
        }
      }
    }

    ticks++;

    XY_end_frame(true);
  } while (!done);

  XY_quit();

  return 0;
}

bool
handle_intersect(XY_lines* lines, XY_fixed x1, XY_fixed y1, XY_fixed* x2, XY_fixed* y2)
{
  XY_fixed newx = 0;
  XY_fixed newy = 0;
  XY_intersection result = XY_INTERSECTION_NONE;

  XY_line l = {.x1 = x1, .y1 = y1, .x2 = *x2, .y2 = *y2};

  for (int i = 0; i < lines->count; i++)
  {
    if ((lines->lines[i].x1 == l.x1 && lines->lines[i].y1 == l.y1) || (lines->lines[i].x1 == l.x2 && lines->lines[i].y1 == l.y2) || (lines->lines[i].x2 == l.x1 && lines->lines[i].y2 == l.y1) || (lines->lines[i].x2 == l.x2 && lines->lines[i].y2 == l.y2))
    {
      /* Point A and Point B touch where they connect; that's ok */
    }
    else
    {
      if (XY_lines_intersect(lines->lines[i], l, &newx, &newy, &result))
      {
        if (result == XY_INTERSECTION_INTERSECTING)
        {
          *x2 = newx;
          *y2 = newy;

          lines->count -= i;
          memcpy(&lines->lines[0], &lines->lines[i], sizeof(XY_line) * lines->count);

          lines->lines[0].x1 = *x2;
          lines->lines[0].y1 = *y2;

          return true;
        }
      }
    }
  }

  return false;
}

void
add_point(XY_fixed x, XY_fixed y)
{
  int found = -1;

  for (int i = 0; i < MAX_POINTS && found == -1; i++)
  {
    if (points[i].alive == false)
    {
      found = i;
    }
  }

  if (found == -1)
  {
    found = rand() % MAX_POINTS;
  }

  points[found].alive = true;
  points[found].x = XY_screenx_to_canvasx(x);
  points[found].y = XY_screenx_to_canvasx(y);
}
