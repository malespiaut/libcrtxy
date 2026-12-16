/*
  drawlines.c

  Test app for CRT X-Y library (libcrtxy)
  http://libcrtxy.sf.net/

  Bill Kendrick <bill@newbreedsoftware.com>

  July 29, 2008 - August 12, 2008
*/

#include <crtxy.h>

int
main(int argc, char* argv[])
{
  XY_options opts = {};
  SDL_Event event = {};

  XY_default_options(&opts);

  printf("\nDefault options:\n");
  XY_print_options(stdout, opts);

  int ret = XY_load_options(&opts);
  if (!ret)
  {
    return 1;
  }

  printf("\nAfter loading options:\n");
  XY_print_options(stdout, opts);

  ret = XY_parse_envvars(&opts);
  if (!ret)
  {
    return 1;
  }

  printf("\nAfter parsing enviornment variables:\n");
  XY_print_options(stdout, opts);

  ret = XY_parse_options(&argc, argv, &opts);
  if (ret != 0)
  {
    fprintf(stderr, "Error setting libcrtxy options: %s\n", XY_errstr());
    fprintf(stderr, "Failed on %s\n", argv[ret]);
    return 1;
  }

  printf("\nAfter parsing options:\n");
  XY_print_options(stdout, opts);

  if (!XY_init(&opts, 32 << XY_FIXED_SHIFT, 24 << XY_FIXED_SHIFT))
  {
    fprintf(stderr, "Error initializing libcrtxy: %s\n", XY_errstr());
    XY_print_options(stderr, opts);
    return 1;
  }

  XY_color black = XY_setcolor(0x00, 0x00, 0x00, 0x00);

  XY_bitmap* bkgd = XY_load_bitmap("./testdata/test-bkgd2.png");

  XY_set_background(black, bkgd, 0, 0, XY_POS_LEFT | XY_POS_TOP, XY_SCALE_STRETCH);

  int n = 3;
  bool done = false;
  bool showbkgd = true;

  do
  {
    XY_start_frame(10);

    for (int i = 0; i < 16; i++)
    {
      for (int a = 0; a < 360; a = a + (360 / n))
      {
        int x1 = (XY_cos(a) * i) + (16 << XY_FIXED_SHIFT);
        int y1 = (-XY_sin(a) * i) + (12 << XY_FIXED_SHIFT);
        int x2 = (XY_cos(a + (360 / n)) * i) + (16 << XY_FIXED_SHIFT);
        int y2 = (-XY_sin(a + (360 / n)) * i) + (12 << XY_FIXED_SHIFT);

        XY_color color = XY_setcolor((a * 255) / 360, 0xff, 255 - ((a * 255) / 720), i * 16);

        XY_draw_line(x1, y1, x2, y2, color, XY_THIN);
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
        else if (event.key.keysym.sym == SDLK_b)
        {
          showbkgd = !showbkgd;
          XY_enable_background(showbkgd);
        }
      }
    }

    n++;
    if (n >= 30)
    {
      n = 3;
    }
  } while (!done);

  XY_quit();

  return 0;
}
