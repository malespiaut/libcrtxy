/*
  crtxy.c

  CRT X-Y library (libcrtxy)
  http://libcrtxy.sf.net/

  Bill Kendrick <bill@newbreedsoftware.com>

  July 29, 2008 - October 9, 2009
*/

#include <math.h>
#include <stddef.h>
#include <stdlib.h>

#include <SDL_image.h>

#include "crtxy.h"
#include "gamma_2_2.h"
#include "types.h"

#define XY_DIRTY_RECT_STEP 128

SDL_Surface* XY_screen;
i32 XY_canvasw;
i32 XY_canvash;
u32 XY_background_color;
u8 XY_background_r;
u8 XY_background_g;
u8 XY_background_b;
XY_bitmap* XY_background_bitmap;
bool XY_background_bitmap_possible;
bool XY_antialias;
bool XY_gamma_correction;
bool XY_background_bitmap_enabled;
SDL_Rect XY_background_dest;
u32 XY_want_fps;
u32 XY_start_time;
XY_err XY_err_code;
SDL_Rect* XY_dirty_rects;
SDL_Rect* XY_dirty_rects_erasure;
SDL_Rect* XY_dirty_rects_all;
int XY_dirty_rect_count;
int XY_dirty_rect_erasure_count;
int XY_dirty_rect_max;
bool XY_background_change;

void (*putpixel)(SDL_Surface*, int, int, u32, i32 alph, u16* gamma_s2l, u8* gamma_l2s);
u32 (*getpixel)(SDL_Surface* surface, int x, int y);
SDL_Surface* (*scale_surf)(SDL_Surface* orig, int new_w, int new_h);

const char* XY_errstr_txt[NUM_XY_ERRS] = {"", "Bad argument to option", "Unknown option", "Can't open file", "Can't allocate memory", "Can't initialize SDL video", "Can't open display", "Unsupported display depth (bpp)", "Can't decode bitmap", "Can't convert surface", "Can't scale surface"};

/* Private functions and macros: */

void blend(u8* dest_r, u8* dest_g, u8* dest_b, u8 src1_r, u8 src1_g, u8 src1_b, u8 src2_r, u8 src2_g, u8 src2_b, i32 alpha, u16* gamma_s2l, u8* gamma_l2s);

void putpixel_16(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s);
void putpixel_24(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s);
void putpixel_32(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s);

void putpixel_fakea_16(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s);
void putpixel_fakea_24(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s);
void putpixel_fakea_32(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s);

void putpixel_reala_16(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s);
void putpixel_reala_24(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s);
void putpixel_reala_32(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s);

void XY_closest_mode(SDL_Rect** modes, int* w, int* h);

u32 getpixel_16(SDL_Surface* surface, int x, int y);
u32 getpixel_24(SDL_Surface* surface, int x, int y);
u32 getpixel_32(SDL_Surface* surface, int x, int y);

#define XY_color_to_sdl_color(color) SDL_MapRGB(XY_screen->format, ((color) >> 24) & 0xFF, ((color) >> 16) & 0xFF, ((color) >> 8) & 0xFF)

SDL_Surface* scale_surf_best(SDL_Surface* orig, int new_w, int new_h);
SDL_Surface* scale_surf_fast(SDL_Surface* orig, int new_w, int new_h);

void XY_draw_line_xiaolinwu(i32 fsx1, i32 fsy1, i32 fsx2, i32 fsy2, XY_color color, u16* gamma_s2l, u8* gamma_l2s);
void XY_draw_line_bresenham(i32 fsx1, i32 fsy1, i32 fsx2, i32 fsy2, XY_color);
bool XY_clip(i32* x1, i32* y1, i32* x2, i32* y2, i32 xmin, i32 ymin, i32 xmax, i32 ymax);

int XY_grab_envvar(char* v, int* i, int* o, char** s);
void XY_complain_envvar(char* v, char* okay);

void XY_add_dirty_rect(int x1, int y1, int x2, int y2);
void XY_merge_dirty_rects(SDL_Rect* rects, int* cnt);
bool XY_rects_intersect(SDL_Rect* rects, int r1, int r2);
void XY_rects_combine(SDL_Rect* rects, int r1, int r2);

/* Arrays init */

i32 XY_trig[91] = {0}; /* cos(0) * 65536 does not fit in u16 */

void
XY_trig_init(void)
{
  for (size i = 0; i < 91; ++i)
  {
    XY_trig[i] = (i32)lround(cos(i * M_PI / 180.0) * XY_FIXED_ONE);
  }
}

u16 XY_gamma_screen_to_linear_2_2[256] = {0};

void
gamma_s2l_init(void)
{
  for (size i = 0; i < 256; ++i)
  {
    XY_gamma_screen_to_linear_2_2[i] = (u16)floor(pow(i / 255.0, 2.2 /* target_gamma*/) * 65535.0);
  }
}

u8 XY_gamma_linear_to_screen_2_2[65536] = {0};

void
gamma_l2s_init(void)
{
  for (size i = 0; i < 65536; ++i)
  {
    XY_gamma_linear_to_screen_2_2[i] = (u8)floor(pow(i / 65535.0, 1.0 / 2.2 /*reverse_target_gamma*/) * 255.0);
  }
}

/* Public functions: */

void
XY_default_options(XY_options* opts)
{
  opts->displayw = 320;
  opts->displayh = 240;
  opts->displaybpp = 16;
  opts->fullscreen = XY_OPT_WINDOWED;
  opts->alpha = XY_OPT_ALPHA_BLEND;
  opts->antialias = true;
  opts->gamma_correction = true;
  opts->blur = false;
  opts->additive = false;
  opts->backgrounds = true;
  opts->scaling = XY_OPT_SCALE_FAST;
}

int
XY_grab_envvar(char* v, int* i, int* o, char** s)
{
  if (getenv(v) != NULL)
  {
    *s = getenv(v);
    *i = atoi(*s);
    if (strcmp(*s, "ON") == 0 || strcmp(*s, "on") == 0)
    {
      *o = 1;
    }
    else if (strcmp(*s, "OFF") == 0 || strcmp(*s, "off") == 0)
    {
      *o = 0;
    }
    else
    {
      *o = -1;
    }

    return 1;
  }
  else
  {
    *s = "";
    *i = 0;
    *o = -1;

    return 0;
  }
}

void
XY_complain_envvar(char* v, char* okay)
{
  fprintf(stderr, "Error: Bad libcrtxy environment variable setting: %s=%s\n", v, getenv(v));

  if (okay != NULL)
  {
    fprintf(stderr, "  %s must be one of: %s\n", v, okay);
  }

  XY_err_code = XY_ERR_OPTION_BAD;
}

bool
XY_parse_envvars(XY_options* opts)
{
  int nextint = 0;
  int nexton = 0;
  char* nextstr = "";

  XY_err_code = XY_ERR_NONE;

  if (XY_grab_envvar("CRTXY_WIDTH", &nextint, &nexton, &nextstr))
  {
    if (nextint != 0)
    {
      opts->displayw = nextint;
    }
    else
    {
      XY_complain_envvar("CRTXY_WIDTH", NULL);
      return false;
    }
  }

  if (XY_grab_envvar("CRTXY_HEIGHT", &nextint, &nexton, &nextstr))
  {
    if (nextint != 0)
    {
      opts->displayh = nextint;
    }
    else
    {
      XY_complain_envvar("CRTXY_HEIGHT", NULL);
      return false;
    }
  }

  if (XY_grab_envvar("CRTXY_BPP", &nextint, &nexton, &nextstr))
  {
    if (nextint == 16 || nextint == 24 || nextint == 32)
    {
      opts->displaybpp = nextint;
    }
    else if (strcmp(nextstr, "ANY") == 0 || strcmp(nextstr, "any") == 0)
    {
      opts->displaybpp = 0;
    }
    else
    {
      XY_complain_envvar("CRTXY_BPP", "16|24|32|ANY");
      return false;
    }
  }

  if (XY_grab_envvar("CRTXY_FULLSCREEN", &nextint, &nexton, &nextstr))
  {
    if (strcmp(nextstr, "ON") == 0 || strcmp(nextstr, "on") == 0)
    {
      opts->fullscreen = XY_OPT_FULLSCREEN_REQUIRED;
    }
    else if (strcmp(nextstr, "OPTIONAL") == 0 || strcmp(nextstr, "optional") == 0)
    {
      opts->fullscreen = XY_OPT_FULLSCREEN_REQUEST;
    }
    else if (strcmp(nextstr, "OFF") == 0 || strcmp(nextstr, "off") == 0)
    {
      opts->fullscreen = XY_OPT_WINDOWED;
    }
  }

  if (XY_grab_envvar("CRTXY_ALPHA", &nextint, &nexton, &nextstr))
  {
    if (strcmp(nextstr, "ON") == 0 || strcmp(nextstr, "on") == 0)
    {
      opts->alpha = XY_OPT_ALPHA_BLEND;
    }
    else if (strcmp(nextstr, "FAKE") == 0 || strcmp(nextstr, "fake") == 0)
    {
      opts->alpha = XY_OPT_ALPHA_FAKE;
    }
    else if (strcmp(nextstr, "OFF") == 0 || strcmp(nextstr, "off") == 0)
    {
      opts->alpha = XY_OPT_ALPHA_OFF;
    }
    else
    {
      XY_complain_envvar("CRTXY_ALPHA", "ON|FAKE|OFF");
      return false;
    }
  }

  if (XY_grab_envvar("CRTXY_GAMMA_CORRECTION", &nextint, &nexton, &nextstr))
  {
    if (nexton != -1)
    {
      opts->gamma_correction = (nexton == 1);
    }
    else
    {
      XY_complain_envvar("CRTXY_GAMMA_CORRECTION", "ON|OFF");
      return false;
    }
  }

  if (XY_grab_envvar("CRTXY_ANTIALIAS", &nextint, &nexton, &nextstr))
  {
    if (nexton != -1)
    {
      opts->antialias = (nexton == 1);
    }
    else
    {
      XY_complain_envvar("CRTXY_ANTIALIAS", "ON|OFF");
      return false;
    }
  }

  if (XY_grab_envvar("CRTXY_BLUR", &nextint, &nexton, &nextstr))
  {
    if (nexton != -1)
    {
      opts->blur = (nexton == 1);
    }
    else
    {
      XY_complain_envvar("CRTXY_BLUR", "ON|OFF");
      return false;
    }
  }

  if (XY_grab_envvar("CRTXY_ADDITIVE", &nextint, &nexton, &nextstr))
  {
    if (nexton != -1)
    {
      opts->additive = (nexton == 1);
    }
    else
    {
      XY_complain_envvar("CRTXY_ADDITIVE", "ON|OFF");
      return false;
    }
  }

  if (XY_grab_envvar("CRTXY_BACKGROUNDS", &nextint, &nexton, &nextstr))
  {
    if (nexton != -1)
    {
      opts->backgrounds = (nexton == 1);
    }
    else
    {
      XY_complain_envvar("CRTXY_BACKGROUNDS", "ON|OFF");
      return false;
    }
  }

  if (XY_grab_envvar("CRTXY_SCALING", &nextint, &nexton, &nextstr))
  {
    if (strcmp(nextstr, "BEST") == 0 || strcmp(nextstr, "best") == 0)
    {
      opts->scaling = XY_OPT_SCALE_BEST;
    }
    else if (strcmp(nextstr, "FAST") == 0 || strcmp(nextstr, "fast") == 0)
    {
      opts->scaling = XY_OPT_SCALE_FAST;
    }
    else
    {
      XY_complain_envvar("CRTXY_SCALING", "BEST|FAST");
      return false;
    }
  }

  return true;
}

int
XY_parse_options(int* argc, char* argv[], XY_options* opts)
{
  int nextint = 0;
  char* nextstr = NULL;

  XY_err_code = XY_ERR_NONE;
  int err_arg = 0;

  for (int i = 0; i < *argc && XY_err_code == XY_ERR_NONE; i++)
  {
    int eat = 0;

    if (strcmp(argv[i], "--") == 0)
    {
      /* Double-dash says "end of options", so break out */
      i = *argc;
    }
    else
    {
      if (i < (*argc - 1))
      {
        nextint = atoi(argv[i + 1]);
        nextstr = argv[i + 1];
      }
      else
      {
        nextint = 0;
        nextstr = "";
      }

      if (strcmp(argv[i], "--help-crtxy") == 0)
      {
        printf("\n");
        printf("%s [options] ...\n", argv[0]);
        printf("\n");
        printf("Options specific to libcrtxy drawing library:\n");
        printf("  --crtxy-width WIDTH         Set screen width (pixels)\n");
        printf("  --crtxy-height HEIGHT       Set screen height (pixels)\n");
        printf("  --crtxy-bpp [16|24|32|any]  Set depth (bits per pixel)\n");
        printf("  --crtxy-fullscreen          Fullscreen mode required\n");
        printf("  --crtxy-fullscreen-or-window  Fullscreen mode; fallback to windowed\n");
        printf("  --crtxy-windowed            Windowed mode\n");
        printf("  --crtxy-alpha [on|off|fake] Alpha-blending ('fake' is against bgkd color\n");
        printf("  --crtxy-antialias [on|off]  Anti-aliased (smoother) lines\n");
        printf("  --crtxy-gamma-correction [on|off]  Gamma-corrected anti-aliased lines\n");
        printf("  --crtxy-blur [on|off]       Blur all lines effect\n");
        printf("  --crtxy-additive [on|off]   Brighten lines that cross\n");
        printf("  --crtxy-backgrounds [on|off]  Enable or disable background bitmaps\n");
        printf("  --crtxy-scaling [best|fast] Set bitmap scaling quality\n");
        printf("\n");

        exit(0);
      }
      else if (strcmp(argv[i], "--crtxy-width") == 0)
      {
        if (nextint != 0)
        {
          opts->displayw = nextint;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strcmp(argv[i], "--crtxy-height") == 0)
      {
        if (nextint != 0)
        {
          opts->displayh = nextint;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strcmp(argv[i], "--crtxy-bpp") == 0)
      {
        if (nextint == 16 || nextint == 24 || nextint == 32)
        {
          opts->displaybpp = nextint;
          eat = 2;
        }
        else if (strcmp(nextstr, "any") == 0)
        {
          opts->displaybpp = 0;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strcmp(argv[i], "--crtxy-fullscreen") == 0)
      {
        opts->fullscreen = XY_OPT_FULLSCREEN_REQUIRED;
        eat = 1;
      }
      else if (strcmp(argv[i], "--crtxy-fullscreen-or-window") == 0)
      {
        opts->fullscreen = XY_OPT_FULLSCREEN_REQUEST;
        eat = 1;
      }
      else if (strcmp(argv[i], "--crtxy-windowed") == 0)
      {
        opts->fullscreen = XY_OPT_WINDOWED;
        eat = 1;
      }
      else if (strcmp(argv[i], "--crtxy-alpha") == 0)
      {
        if (strcmp(nextstr, "on") == 0)
        {
          opts->alpha = XY_OPT_ALPHA_BLEND;
          eat = 2;
        }
        else if (strcmp(nextstr, "fake") == 0)
        {
          opts->alpha = XY_OPT_ALPHA_FAKE;
          eat = 2;
        }
        else if (strcmp(nextstr, "off") == 0)
        {
          opts->alpha = XY_OPT_ALPHA_OFF;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strcmp(argv[i], "--crtxy-antialias") == 0)
      {
        if (strcmp(nextstr, "on") == 0)
        {
          opts->antialias = true;
          eat = 2;
        }
        else if (strcmp(nextstr, "off") == 0)
        {
          opts->antialias = false;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strcmp(argv[i], "--crtxy-gamma-correction") == 0)
      {
        if (strcmp(nextstr, "on") == 0)
        {
          opts->gamma_correction = true;
          eat = 2;
        }
        else if (strcmp(nextstr, "off") == 0)
        {
          opts->gamma_correction = false;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strcmp(argv[i], "--crtxy-blur") == 0)
      {
        if (strcmp(nextstr, "on") == 0)
        {
          opts->blur = true;
          eat = 2;
        }
        else if (strcmp(nextstr, "off") == 0)
        {
          opts->blur = false;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strcmp(argv[i], "--crtxy-additive") == 0)
      {
        if (strcmp(nextstr, "on") == 0)
        {
          opts->additive = true;
          eat = 2;
        }
        else if (strcmp(nextstr, "off") == 0)
        {
          opts->additive = false;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strcmp(argv[i], "--crtxy-backgrounds") == 0)
      {
        if (strcmp(nextstr, "on") == 0)
        {
          opts->backgrounds = true;
          eat = 2;
        }
        else if (strcmp(nextstr, "off") == 0)
        {
          opts->backgrounds = false;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strcmp(argv[i], "--crtxy-scaling") == 0)
      {
        if (strcmp(nextstr, "best") == 0)
        {
          opts->scaling = XY_OPT_SCALE_BEST;
          eat = 2;
        }
        else if (strcmp(nextstr, "fast") == 0)
        {
          opts->scaling = XY_OPT_SCALE_FAST;
          eat = 2;
        }
        else
        {
          XY_err_code = XY_ERR_OPTION_BAD;
          err_arg = i;
        }
      }
      else if (strstr(argv[i], "--crtxy") == argv[i])
      {
        XY_err_code = XY_ERR_OPTION_UNKNOWN;
        err_arg = i;
      }
    }

    if (eat > 0 && XY_err_code == XY_ERR_NONE)
    {
      for (int j = i; j + eat < *argc; j++)
      {
        argv[j] = argv[j + eat];
      }

      *argc -= eat;
      i--;
    }
  }

  return err_arg;
}

bool
XY_load_options(XY_options* opts)
{
  bool res = XY_load_options_from_file(XY_INIT_LIB_CONFIG_FILE_GLOBAL, opts, false);
  if (res == false && XY_err_code != XY_ERR_FILE_CANT_OPEN)
  {
    return false;
  }

  if (getenv("HOME") != NULL)
  {
    char* fname = (char*)malloc(strlen(getenv("HOME")) + strlen(XY_INIT_LIB_CONFIG_FILE_LOCAL) + 2);
    if (fname == NULL)
    {
      XY_err_code = XY_ERR_MEM_CANT_ALLOC;
      return false;
    }

    sprintf(fname, "%s/%s", getenv("HOME"), XY_INIT_LIB_CONFIG_FILE_LOCAL);

    res = XY_load_options_from_file(fname, opts, false);
    free(fname);
    if (res == false && XY_err_code != XY_ERR_FILE_CANT_OPEN)
    {
      return false;
    }
  }

  return true;
}

bool
XY_load_options_from_file(char* fname, XY_options* opts, bool ignore_unknowns)
{
  char line[256] = {};
  int nextint = 0;
  int nexton = 0;
  char* nextstr = NULL;

  XY_err_code = XY_ERR_NONE;

  FILE* fi = fopen(fname, "r");
  if (fi == NULL)
  {
    XY_err_code = XY_ERR_FILE_CANT_OPEN;
    return false;
  }

  int i = 0;
  while (XY_err_code == XY_ERR_NONE)
  {
    /* Stop on a read error too: feof() stays false then, so this used to loop forever. */
    if (fgets(line, sizeof(line), fi) == NULL || feof(fi))
    {
      if (ferror(fi))
      {
        XY_err_code = XY_ERR_FILE_CANT_OPEN;
      }
      break;
    }
    if (strlen(line) > 0)
    {
      line[strlen(line) - 1] = '\0';
    }
    i++;

    if (strchr(line, '=') != NULL)
    {
      nextstr = (char*)(strchr(line, '=') + 1);
      nextint = atoi(nextstr);
      if (strcmp(nextstr, "on") == 0)
      {
        nexton = 1;
      }
      else if (strcmp(nextstr, "off") == 0)
      {
        nexton = 0;
      }
      else
      {
        nexton = -1;
      }
    }
    else
    {
      nextint = 0;
      nexton = -1;
      nextstr = "";
    }

    if (line[0] == '#' || line[0] == '\0')
    {
      /* Comment or blank; ignore this line */
    }
    else if (strstr(line, "crtxy-width=") == line)
    {
      if (nextint != 0)
      {
        opts->displayw = nextint;
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else if (strstr(line, "crtxy-height=") == line)
    {
      if (nextint != 0)
      {
        opts->displayh = nextint;
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else if (strstr(line, "crtxy-bpp=") == line)
    {
      if (nextint == 16 || nextint == 24 || nextint == 32)
      {
        opts->displaybpp = nextint;
      }
      else if (strcmp(nextstr, "any") == 0)
      {
        opts->displaybpp = 0;
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else if (strcmp(line, "crtxy-windowed") == 0)
    {
      opts->fullscreen = XY_OPT_WINDOWED;
    }
    else if (strcmp(line, "crtxy-fullscreen") == 0)
    {
      opts->fullscreen = XY_OPT_FULLSCREEN_REQUIRED;
    }
    else if (strcmp(line, "crtxy-fullscreen-or-window") == 0)
    {
      opts->fullscreen = XY_OPT_FULLSCREEN_REQUEST;
    }
    else if (strstr(line, "crtxy-alpha=") == line)
    {
      if (nexton != -1)
      {
        opts->alpha = (nexton ? XY_OPT_ALPHA_BLEND : XY_OPT_ALPHA_OFF);
      }
      else if (strcmp(nextstr, "fake") == 0)
      {
        opts->alpha = XY_OPT_ALPHA_FAKE;
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else if (strstr(line, "crtxy-antialias=") == line)
    {
      if (nexton != -1)
      {
        opts->antialias = (nexton == 1);
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else if (strstr(line, "crtxy-gamma-correction=") == line)
    {
      if (nexton != -1)
      {
        opts->gamma_correction = (nexton == 1);
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else if (strstr(line, "crtxy-blur=") == line)
    {
      if (nexton != -1)
      {
        opts->blur = (nexton == 1);
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else if (strstr(line, "crtxy-additive=") == line)
    {
      if (nexton != -1)
      {
        opts->additive = (nexton == 1);
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else if (strstr(line, "crtxy-backgrounds=") == line)
    {
      if (nexton != -1)
      {
        opts->backgrounds = (nexton == 1);
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else if (strstr(line, "crtxy-scaling=") == line)
    {
      if (strcmp(nextstr, "best") == 0)
      {
        opts->scaling = XY_OPT_SCALE_BEST;
      }
      else if (strcmp(nextstr, "fast") == 0)
      {
        opts->scaling = XY_OPT_SCALE_FAST;
      }
      else
      {
        XY_err_code = XY_ERR_OPTION_BAD;
      }
    }
    else
    {
      if (ignore_unknowns == false)
      {
        fprintf(stderr, "Error: Unknown libcrtxy option, %s line %d: %s\n", fname, i, line);
        XY_err_code = XY_ERR_OPTION_UNKNOWN;
      }
    }
  }
  fclose(fi);

  return XY_err_code == XY_ERR_NONE;
}

/* Leaves w and h alone when SDL reports no modes (NULL) or any size works (-1). */
void
XY_closest_mode(SDL_Rect** modes, int* w, int* h)
{
  if (modes == NULL || modes == (SDL_Rect**)-1)
  {
    return;
  }

  int best_w = *w;
  int best_h = *h;
  int best_dist = -1;
  for (int i = 0; modes[i] != NULL; i++)
  {
    int dist = abs(modes[i]->w - *w) + abs(modes[i]->h - *h);
    if (best_dist < 0 || dist < best_dist)
    {
      best_dist = dist;
      best_w = modes[i]->w;
      best_h = modes[i]->h;
    }
  }
  *w = best_w;
  *h = best_h;
}

bool
XY_init(XY_options* opts, i32 canvasw, i32 canvash)
{
  /* Init arrays */
  XY_trig_init();
  gamma_s2l_init();
  gamma_l2s_init();

  XY_err_code = XY_ERR_NONE;

  if (SDL_WasInit(0) != 0)
  {
    /* Caller initialized SDL before calling XY_init() */

    if (SDL_WasInit(SDL_INIT_VIDEO) == 0)
    {
      /* Caller did not yet initialize video, so we must */

      if (SDL_InitSubSystem(SDL_INIT_VIDEO) < 0)
      {
        XY_err_code = XY_ERR_INIT_VIDEO;
        return false;
      }
    }
  }
  else
  {
    /* None of SDL was init yet, so call SDL_Init() directly: */

    if (SDL_Init(SDL_INIT_VIDEO) < 0)
    {
      XY_err_code = XY_ERR_INIT_VIDEO;
      return false;
    }
  }

  XY_canvasw = canvasw;
  XY_canvash = canvash;

  XY_dirty_rect_count = 0;
  XY_dirty_rect_max = XY_DIRTY_RECT_STEP;
  XY_dirty_rects = (SDL_Rect*)calloc(XY_dirty_rect_max, sizeof(SDL_Rect));
  if (XY_dirty_rects == NULL)
  {
    SDL_Quit();
    XY_err_code = XY_ERR_MEM_CANT_ALLOC;
    return false;
  }

  XY_dirty_rects_erasure = (SDL_Rect*)calloc(XY_dirty_rect_max, sizeof(SDL_Rect));
  if (XY_dirty_rects_erasure == NULL)
  {
    free(XY_dirty_rects);
    SDL_Quit();
    XY_err_code = XY_ERR_MEM_CANT_ALLOC;
    return false;
  }

  XY_dirty_rects_all = (SDL_Rect*)calloc(XY_dirty_rect_max * 2, sizeof(SDL_Rect));
  if (XY_dirty_rects_all == NULL)
  {
    free(XY_dirty_rects);
    free(XY_dirty_rects_erasure);
    SDL_Quit();
    XY_err_code = XY_ERR_MEM_CANT_ALLOC;
    return false;
  }

  if (opts->fullscreen == XY_OPT_WINDOWED)
  {
    XY_screen = SDL_SetVideoMode(opts->displayw, opts->displayh, opts->displaybpp, SDL_SWSURFACE);
  }
  else
  {
    int fullw = opts->displayw;
    int fullh = opts->displayh;
    XY_closest_mode(SDL_ListModes(NULL, SDL_SWSURFACE | SDL_FULLSCREEN), &fullw, &fullh);
    XY_screen = SDL_SetVideoMode(fullw, fullh, opts->displaybpp, SDL_SWSURFACE | SDL_FULLSCREEN);

    if (XY_screen == NULL)
    {
      if (opts->fullscreen == XY_OPT_FULLSCREEN_REQUEST)
      {
        XY_screen = SDL_SetVideoMode(opts->displayw, opts->displayh, opts->displaybpp, SDL_SWSURFACE);
      }
    }
  }

  if (XY_screen == NULL)
  {
    SDL_Quit();
    XY_err_code = XY_ERR_INIT_DISPLAY;
    return false;
  }

  XY_background_color = SDL_MapRGB(XY_screen->format, 0x00, 0x00, 0x00);
  XY_background_r = 0;
  XY_background_g = 0;
  XY_background_b = 0;
  XY_background_bitmap = NULL;
  XY_background_bitmap_enabled = false;
  XY_background_dest.x = 0;
  XY_background_dest.y = 0;

  XY_background_bitmap_possible = opts->backgrounds;

  /* Determine which functions to use, based on display we actually got,
     and rendering options: */

  int Bpp = XY_screen->format->BytesPerPixel;

  if (Bpp == 4)
  {
    getpixel = getpixel_32;
  }
  else if (Bpp == 3)
  {
    getpixel = getpixel_24;
  }
  else if (Bpp == 2)
  {
    getpixel = getpixel_16;
  }
  else
  {
    /* Unsupported depth */
    XY_err_code = XY_ERR_INIT_UNSUPPORTED_BPP;
    return false;
  }

  XY_antialias = opts->antialias;
  XY_gamma_correction = opts->gamma_correction;

  if (opts->alpha == XY_OPT_ALPHA_FAKE)
  {
    /* Fake alpha blending (blend with background color) */
    if (Bpp == 4)
    {
      putpixel = putpixel_fakea_32;
    }
    else if (Bpp == 3)
    {
      putpixel = putpixel_fakea_24;
    }
    else if (Bpp == 2)
    {
      putpixel = putpixel_fakea_16;
    }
  }
  else if (opts->alpha == XY_OPT_ALPHA_BLEND)
  {
    /* Real alpha blending (blend with current pixel) */
    if (Bpp == 4)
    {
      putpixel = putpixel_reala_32;
    }
    else if (Bpp == 3)
    {
      putpixel = putpixel_reala_24;
    }
    else if (Bpp == 2)
    {
      putpixel = putpixel_reala_16;
    }
  }
  else
  {
    /* No alpha blending */
    if (Bpp == 4)
    {
      putpixel = putpixel_32;
    }
    else if (Bpp == 3)
    {
      putpixel = putpixel_24;
    }
    else if (Bpp == 2)
    {
      putpixel = putpixel_16;
    }
  }

  if (opts->scaling == XY_OPT_SCALE_BEST)
  {
    scale_surf = scale_surf_best;
  }
  else
  {
    scale_surf = scale_surf_fast;
  }

  return true;
}

void
XY_quit(void)
{
  if (XY_background_bitmap != NULL)
  {
    XY_free_bitmap(XY_background_bitmap);
  }

  if (XY_dirty_rects != NULL)
  {
    free(XY_dirty_rects);
  }
  if (XY_dirty_rects_erasure != NULL)
  {
    free(XY_dirty_rects_erasure);
  }
  if (XY_dirty_rects_all != NULL)
  {
    free(XY_dirty_rects_all);
  }

  SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

XY_err
XY_errcode(void)
{
  return XY_err_code;
}

const char*
XY_errstr(void)
{
  return XY_errstr_txt[XY_err_code];
}

void
XY_print_options(FILE* fi, XY_options opts)
{
  fprintf(fi, "Screen size: %d x %d pixels\n", opts.displayw, opts.displayh);
  fprintf(fi, "Screen depth: %d bpp\n", opts.displaybpp);
  fprintf(fi, "Fullscreen: %s\n", opts.fullscreen == XY_OPT_WINDOWED ? "no" : (opts.fullscreen == XY_OPT_FULLSCREEN_REQUEST ? "requested" : "required"));
  fprintf(fi, "Alpha-blending: %s\n", opts.alpha == XY_OPT_ALPHA_BLEND ? "real" : (opts.alpha == XY_OPT_ALPHA_FAKE ? "fake" : "off"));
  fprintf(fi, "Antialiasing: %s\n", opts.antialias ? "on" : "off");
  fprintf(fi, "Gamma Correction: %s\n", opts.gamma_correction ? "on" : "off");
  fprintf(fi, "Blurring: %s\n", opts.blur ? "on" : "off");
  fprintf(fi, "Additive effect: %s\n", opts.additive ? "on" : "off");
  fprintf(fi, "Background bitmaps: %s\n", opts.backgrounds ? "on" : "off");
  fprintf(fi, "Scaling: %s\n", opts.scaling == XY_OPT_SCALE_BEST ? "best" : "fast");
}

XY_bitmap*
XY_load_bitmap(char* filename)
{
  XY_err_code = XY_ERR_NONE;

  XY_bitmap* xyb = (XY_bitmap*)calloc(1, sizeof(XY_bitmap));
  if (xyb == NULL)
  {
    XY_err_code = XY_ERR_MEM_CANT_ALLOC;
    return NULL;
  }

  SDL_Surface* surf = IMG_Load(filename);
  if (surf == NULL)
  {
    free(xyb);
    XY_err_code = XY_ERR_BITMAP_CANT_DECODE;
    return NULL;
  }

  SDL_Surface* dispsurf = SDL_DisplayFormatAlpha(surf);
  SDL_FreeSurface(surf);
  if (dispsurf == NULL)
  {
    free(xyb);
    XY_err_code = XY_ERR_BITMAP_CANT_CONVERT;
    return NULL;
  }

  xyb->surf = dispsurf;

  return xyb;
}

XY_bitmap*
XY_load_bitmap_from_buffer(unsigned char* buffer, int len)
{
  XY_err_code = XY_ERR_NONE;

  if (buffer == NULL || len == 0)
  {
    XY_err_code = XY_ERR_BITMAP_CANT_DECODE;
    return NULL;
  }

  XY_bitmap* xyb = (XY_bitmap*)calloc(1, sizeof(XY_bitmap));
  if (xyb == NULL)
  {
    XY_err_code = XY_ERR_MEM_CANT_ALLOC;
    return NULL;
  }

  SDL_RWops* rw = SDL_RWFromMem((void*)buffer, len);

  SDL_Surface* surf = IMG_Load_RW(rw, 0);
  if (surf == NULL)
  {
    free(xyb);
    XY_err_code = XY_ERR_BITMAP_CANT_DECODE;
    return NULL;
  }

  SDL_Surface* dispsurf = SDL_DisplayFormatAlpha(surf);
  SDL_FreeSurface(surf);
  if (dispsurf == NULL)
  {
    free(xyb);
    XY_err_code = XY_ERR_BITMAP_CANT_CONVERT;
    return NULL;
  }

  xyb->surf = dispsurf;

  return xyb;
}

void
XY_free_bitmap(XY_bitmap* bitmap)
{
  if (bitmap != NULL)
  {
    if (bitmap->surf != NULL)
    {
      SDL_FreeSurface(bitmap->surf);
    }

    free(bitmap);
  }
}

bool
XY_set_background(XY_color color, XY_bitmap* bitmap, i32 x, i32 y, int posflags, int scaling)
{
  int posx = 0;
  int posy = 0;

  XY_err_code = XY_ERR_NONE;

  XY_background_change = true;

  XY_background_r = (color >> 24) & 0xFF;
  XY_background_g = (color >> 16) & 0xFF;
  XY_background_b = (color >> 8) & 0xFF;
  XY_background_color = SDL_MapRGB(XY_screen->format, XY_background_r, XY_background_g, XY_background_b);

  if (XY_background_bitmap != NULL)
  {
    XY_free_bitmap(XY_background_bitmap);
  }

  if (bitmap != NULL && bitmap->surf != NULL && XY_background_bitmap_possible)
  {
    int w = bitmap->surf->w;
    int h = bitmap->surf->h;

    XY_background_bitmap_enabled = true;
    XY_background_bitmap = (XY_bitmap*)calloc(1, sizeof(XY_bitmap));
    if (XY_background_bitmap == NULL)
    {
      XY_err_code = XY_ERR_MEM_CANT_ALLOC;
      return false;
    }

    if (scaling == XY_SCALE_STRETCH)
    {
      w = XY_screen->w;
      h = XY_screen->h;
    }
    else if (scaling == XY_SCALE_KEEP_ASPECT_WIDE)
    {
      h = (((h << XY_FIXED_SHIFT) / w) * XY_screen->w) >> XY_FIXED_SHIFT;
      w = XY_screen->w;
    }
    else if (scaling == XY_SCALE_KEEP_ASPECT_TALL)
    {
      w = (((w << XY_FIXED_SHIFT) / h) * XY_screen->h) >> XY_FIXED_SHIFT;
      h = XY_screen->h;
    }

    if (w != bitmap->surf->w || h != bitmap->surf->h)
    {
      /* What we calculated is different from what we have; scale it! */
      SDL_Surface* scaled_surf = scale_surf(bitmap->surf, w, h);
      if (scaled_surf == NULL)
      {
        free(XY_background_bitmap);
        XY_background_bitmap = NULL;
        XY_err_code = XY_ERR_BITMAP_CANT_SCALE;
        return false;
      }
      XY_background_bitmap->surf = SDL_DisplayFormatAlpha(scaled_surf);
      SDL_FreeSurface(scaled_surf);
    }
    else
    {
      XY_background_bitmap->surf = SDL_DisplayFormatAlpha(bitmap->surf);
    }

    if (XY_background_bitmap->surf == NULL)
    {
      free(XY_background_bitmap);
      XY_background_bitmap = NULL;
      XY_err_code = XY_ERR_BITMAP_CANT_CONVERT;
      return false;
    }

    /* Position */
    if (posflags & XY_POS_HCENTER)
    {
      posx = (XY_screen->w - w) / 2;
    }
    else if (posflags & XY_POS_RIGHT)
    {
      posx = XY_screen->w - w;
    }
    else
    {
      posx = 0;
    }

    if (posflags & XY_POS_VCENTER)
    {
      posy = (XY_screen->h - h) / 2;
    }
    else if (posflags & XY_POS_BOTTOM)
    {
      posy = XY_screen->h - h;
    }
    else
    {
      posy = 0;
    }

    /* Nudge */
    XY_background_dest.x = posx + x;
    XY_background_dest.y = posy + y;
  }
  else
  {
    /* No bitmap being used */
    XY_background_bitmap_enabled = false;
    XY_background_bitmap = NULL;
  }

  return true;
}

static u8
bilerp(u8 c00, u8 c10, u8 c01, u8 c11, u32 fx, u32 fy)
{
  u64 top = (u64)c00 * (XY_FIXED_ONE - fx) + (u64)c10 * fx;
  u64 bottom = (u64)c01 * (XY_FIXED_ONE - fx) + (u64)c11 * fx;
  return (u8)((top * (XY_FIXED_ONE - fy) + bottom * fy + (1ull << 31)) >> 32);
}

SDL_Surface*
scale_surf_best(SDL_Surface* orig, int new_w, int new_h)
{
  if (orig == NULL || new_w <= 0 || new_h <= 0)
  {
    return NULL;
  }

  /* Area averaging is already the best choice when shrinking. */
  if (new_w <= orig->w && new_h <= orig->h)
  {
    return scale_surf_fast(orig, new_w, new_h);
  }

  u32 (*gp)(SDL_Surface* surface, int x, int y) = NULL;
  void (*pp)(SDL_Surface*, int, int, u32, i32 alph, u16* gamma_s2l, u8* gamma_l2s) = NULL;

  SDL_Surface* s = SDL_CreateRGBSurface(orig->flags, new_w, new_h, orig->format->BitsPerPixel, orig->format->Rmask, orig->format->Gmask, orig->format->Bmask, orig->format->Amask);
  if (s == NULL)
  {
    return NULL;
  }

  if (SDL_MUSTLOCK(s))
  {
    SDL_LockSurface(s);
  }

  if (SDL_MUSTLOCK(orig))
  {
    SDL_LockSurface(orig);
  }

  if (orig->format->BytesPerPixel == 2)
  {
    gp = getpixel_16;
    pp = putpixel_16;
  }
  else if (orig->format->BytesPerPixel == 3)
  {
    gp = getpixel_24;
    pp = putpixel_24;
  }
  else
  {
    gp = getpixel_32;
    pp = putpixel_32;
  }

  for (int y = 0; y < new_h; y++)
  {
    /* Centre-aligned source position, offset by one pixel to stay unsigned; getpixel clamps edge taps. */
    u64 sy = (((u64)(2 * y + 1) * orig->h) << XY_FIXED_SHIFT) / (2 * (u64)new_h) + XY_FIXED_HALF;
    int y0 = (int)(sy >> XY_FIXED_SHIFT) - 1;
    u32 fy = (u32)(sy & (XY_FIXED_ONE - 1));

    for (int x = 0; x < new_w; x++)
    {
      u64 sx = (((u64)(2 * x + 1) * orig->w) << XY_FIXED_SHIFT) / (2 * (u64)new_w) + XY_FIXED_HALF;
      int x0 = (int)(sx >> XY_FIXED_SHIFT) - 1;
      u32 fx = (u32)(sx & (XY_FIXED_ONE - 1));

      u8 c[4][4] = {};
      SDL_GetRGBA(gp(orig, x0, y0), orig->format, &c[0][0], &c[0][1], &c[0][2], &c[0][3]);
      SDL_GetRGBA(gp(orig, x0 + 1, y0), orig->format, &c[1][0], &c[1][1], &c[1][2], &c[1][3]);
      SDL_GetRGBA(gp(orig, x0, y0 + 1), orig->format, &c[2][0], &c[2][1], &c[2][2], &c[2][3]);
      SDL_GetRGBA(gp(orig, x0 + 1, y0 + 1), orig->format, &c[3][0], &c[3][1], &c[3][2], &c[3][3]);

      u8 v[4] = {};
      for (int i = 0; i < 4; i++)
      {
        v[i] = bilerp(c[0][i], c[1][i], c[2][i], c[3][i], fx, fy);
      }

      pp(s, x, y, SDL_MapRGBA(s->format, v[0], v[1], v[2], v[3]), XY_FIXED_ONE, NULL, NULL);
    }
  }

  if (SDL_MUSTLOCK(orig))
  {
    SDL_UnlockSurface(orig);
  }

  if (SDL_MUSTLOCK(s))
  {
    SDL_UnlockSurface(s);
  }

  return s;
}

SDL_Surface*
scale_surf_fast(SDL_Surface* orig, int new_w, int new_h)
{
  u8 r = 0;
  u8 g = 0;
  u8 b = 0;
  u8 a = 0;
  void (*pp)(SDL_Surface*, int, int, u32, i32 alph, u16* gamma_s2l, u8* gamma_l2s) = NULL;
  u32 (*gp)(SDL_Surface* surface, int x, int y) = NULL;

  if (orig == NULL || new_w <= 0 || new_h <= 0)
  {
    return NULL;
  }

  i32 yscale = (orig->h << XY_FIXED_SHIFT) / new_h;
  i32 xscale = (orig->w << XY_FIXED_SHIFT) / new_w;

  i32 f_orig_w = orig->w << XY_FIXED_SHIFT;
  i32 f_orig_h = orig->h << XY_FIXED_SHIFT;

  SDL_Surface* s = SDL_CreateRGBSurface(orig->flags, /* SDL_SWSURFACE, */ new_w, new_h, orig->format->BitsPerPixel, orig->format->Rmask, orig->format->Gmask, orig->format->Bmask, orig->format->Amask);
  if (s == NULL)
  {
    return NULL; /* Caller reports XY_ERR_BITMAP_CANT_SCALE. */
  }

  if (SDL_MUSTLOCK(s))
  {
    SDL_LockSurface(s);
  }

  if (SDL_MUSTLOCK(orig))
  {
    SDL_LockSurface(orig);
  }

  if (orig->format->BytesPerPixel == 2)
  {
    gp = getpixel_16;
  }
  else if (orig->format->BytesPerPixel == 3)
  {
    gp = getpixel_24;
  }
  else /* if (orig->format->BytesPerPixel == 4) */
  {
    gp = getpixel_32;
  }

  if (s->format->BytesPerPixel == 2)
  {
    pp = putpixel_16;
  }
  else if (s->format->BytesPerPixel == 3)
  {
    pp = putpixel_24;
  }
  else /* if (s->format->BytesPerPixel == 4) */
  {
    pp = putpixel_32;
  }

  for (int y = 0; y < new_h; y++)
  {
    for (int x = 0; x < new_w; x++)
    {
      u32 tr = 0;
      u32 tg = 0;
      u32 tb = 0;
      u32 ta = 0;

      int tmp = 0;

      for (i32 src_y = y * yscale; src_y < y * yscale + yscale && src_y < f_orig_h; src_y += XY_FIXED_ONE)
      {
        for (i32 src_x = x * xscale; src_x < x * xscale + xscale && src_x < f_orig_w; src_x += XY_FIXED_ONE)
        {
          SDL_GetRGBA(gp(orig, src_x >> XY_FIXED_SHIFT, src_y >> XY_FIXED_SHIFT), orig->format, &r, &g, &b, &a);

          tr = tr + r;
          tb = tb + b;
          tg = tg + g;
          ta = ta + a;

          tmp++;
        }
      }

      if (tmp != 0)
      {
        tr = tr / tmp;
        tb = tb / tmp;
        tg = tg / tmp;
        ta = (ta * XY_FIXED_ONE) / tmp;

        pp(s, x, y, SDL_MapRGB(s->format, (u8)tr, (u8)tg, (u8)tb), (i32)ta, NULL, NULL);
      }
    }
  }

  if (SDL_MUSTLOCK(orig))
  {
    SDL_UnlockSurface(orig);
  }

  if (SDL_MUSTLOCK(s))
  {
    SDL_UnlockSurface(s);
  }

  return s;
}

XY_color
XY_setcolor(u8 r, u8 g, u8 b, u8 a)
{
  return (r << 24) | (g << 16) | (b << 8) | a;
}

void
XY_getcolor(XY_color c, u8* r, u8* g, u8* b, u8* a)
{
  *r = (c >> 24) & 0xff;
  *g = (c >> 16) & 0xff;
  *b = (c >> 8) & 0xff;
  *a = c & 0xff;
}

void
XY_enable_background(bool enable)
{
  if (XY_background_bitmap_enabled != enable)
  {
    XY_background_change = true;
  }

  XY_background_bitmap_enabled = enable;
}

void
XY_start_frame(int fps)
{
  SDL_Rect src = {};

  if (XY_background_change)
  {
    SDL_FillRect(XY_screen, NULL, XY_background_color);

    if (XY_background_bitmap != NULL && XY_background_bitmap_enabled == true)
    {
      SDL_BlitSurface(XY_background_bitmap->surf, NULL, XY_screen, &XY_background_dest);
    }
  }
  else
  {
    memcpy(XY_dirty_rects_erasure, XY_dirty_rects, sizeof(SDL_Rect) * XY_dirty_rect_count);
    XY_dirty_rect_erasure_count = XY_dirty_rect_count;

    for (int i = 0; i < XY_dirty_rect_count; i++)
    {
      SDL_FillRect(XY_screen, &XY_dirty_rects_erasure[i], XY_background_color);

      if (XY_background_bitmap != NULL && XY_background_bitmap_enabled == true)
      {
        SDL_Rect* dest = &XY_dirty_rects_erasure[i];
        src.x = dest->x - XY_background_dest.x;
        src.y = dest->y - XY_background_dest.y;
        src.w = dest->w;
        src.h = dest->h;

        if (src.x >= 0 && src.y >= 0 && src.x < XY_background_bitmap->surf->w && src.y < XY_background_bitmap->surf->h)
        {
          SDL_BlitSurface(XY_background_bitmap->surf, &src, XY_screen, dest);
        }
      }
    }
  }

  XY_dirty_rect_count = 0;

  XY_want_fps = (fps == 0 ? 1 : fps);
  XY_start_time = SDL_GetTicks();
}

int
XY_end_frame(bool throttle)
{

  if (XY_background_change)
  {
    SDL_Flip(XY_screen);
    XY_background_change = false;
  }
  else
  {
    XY_merge_dirty_rects(XY_dirty_rects, &XY_dirty_rect_count);

    int sz = (sizeof(SDL_Rect) * XY_dirty_rect_count);
    int sz2 = (sizeof(SDL_Rect) * XY_dirty_rect_erasure_count);

    size** ptr = (void*)XY_dirty_rects_all;

    memset(ptr, 0, sz + sz2);
    memcpy(ptr, XY_dirty_rects, sz);

    // ptr = (void *) ((int) ptr + sz);
    ptr = (size**)(((char*)ptr) + sz);
    memcpy(ptr, XY_dirty_rects_erasure, sz2);

    int n = XY_dirty_rect_count + XY_dirty_rect_erasure_count;

    XY_merge_dirty_rects(XY_dirty_rects_all, &n);

    SDL_UpdateRects(XY_screen, n, XY_dirty_rects_all);
  }

  SDL_Delay(1); /* Give up to the OS! */

  u32 end_time = SDL_GetTicks();

  if (throttle)
  {
    if (end_time - XY_start_time < (1000 / XY_want_fps))
    {
      SDL_Delay(XY_start_time + (1000 / XY_want_fps) - end_time);
    }

    end_time = SDL_GetTicks();
  }

  return end_time - XY_start_time;
}

XY_lines*
XY_new_lines(void)
{
  XY_lines* l = (XY_lines*)calloc(1, sizeof(XY_lines));
  if (l == NULL)
  {
    XY_err_code = XY_ERR_MEM_CANT_ALLOC;
    return NULL;
  }

  l->count = 0;
  l->max = 128;
  l->lines = (XY_line*)calloc(l->max, sizeof(XY_line));

  if (l->lines == NULL)
  {
    XY_err_code = XY_ERR_MEM_CANT_ALLOC;
    free(l);
    return NULL;
  }

  return l;
}

XY_lines*
XY_duplicate_lines(XY_lines* src)
{
  if (src == NULL || src->lines == NULL)
  {
    XY_err_code = XY_ERR_LINES_INVALID;
    return NULL;
  }

  XY_lines* l = (XY_lines*)calloc(1, sizeof(XY_lines));
  if (l == NULL)
  {
    XY_err_code = XY_ERR_MEM_CANT_ALLOC;
    return NULL;
  }

  l->count = src->count;
  l->max = ((src->count + 127) / 128) * 128;
  l->lines = (XY_line*)calloc(l->max, sizeof(XY_line));

  if (l->lines == NULL)
  {
    XY_err_code = XY_ERR_MEM_CANT_ALLOC;
    free(l);
    return NULL;
  }

  memcpy(l->lines, src->lines, sizeof(XY_line) * l->count);

  return l;
}

bool
XY_start_lines(XY_lines* lines)
{
  if (lines == NULL)
  {
    XY_err_code = XY_ERR_LINES_INVALID;
    return false;
  }

  lines->count = 0;

  return true;
}

bool
XY_add_line(XY_lines* lines, i32 x1, i32 y1, i32 x2, i32 y2, XY_color color, i32 thickness)
{
  if (lines == NULL)
  {
    XY_err_code = XY_ERR_LINES_INVALID;
    return false;
  }

  if (lines->count >= lines->max)
  {
    XY_line* grown = (XY_line*)realloc(lines->lines, sizeof(XY_line) * (lines->max + 128));
    if (grown == NULL)
    {
      XY_err_code = XY_ERR_MEM_CANT_ALLOC;
      return false;
    }

    memset(grown + lines->max, 0, sizeof(XY_line) * 128); /* realloc leaves the new part uninitialised */
    lines->lines = grown;
    lines->max += 128;
  }

  lines->lines[lines->count].x1 = x1;
  lines->lines[lines->count].y1 = y1;
  lines->lines[lines->count].x2 = x2;
  lines->lines[lines->count].y2 = y2;
  lines->lines[lines->count].color = color;
  lines->lines[lines->count].thickness = thickness;

  lines->count++;

  return true;
}

bool
XY_translate_lines(XY_lines* lines, i32 x, i32 y)
{
  if (lines == NULL || lines->lines == NULL)
  {
    XY_err_code = XY_ERR_LINES_INVALID;
    return false;
  }

  for (int i = 0; i < lines->count; i++)
  {
    lines->lines[i].x1 += x;
    lines->lines[i].y1 += y;
    lines->lines[i].x2 += x;
    lines->lines[i].y2 += y;
  }

  return true;
}

bool
XY_scale_lines(XY_lines* lines, i32 xscale, i32 yscale)
{
  if (lines == NULL || lines->lines == NULL)
  {
    XY_err_code = XY_ERR_LINES_INVALID;
    return false;
  }

  for (int i = 0; i < lines->count; i++)
  {
    lines->lines[i].x1 = XY_mult(lines->lines[i].x1, xscale);
    lines->lines[i].y1 = XY_mult(lines->lines[i].y1, yscale);
    lines->lines[i].x2 = XY_mult(lines->lines[i].x2, xscale);
    lines->lines[i].y2 = XY_mult(lines->lines[i].y2, yscale);
  }

  return true;
}

bool
XY_rotate_lines(XY_lines* lines, int angle)
{
  if (lines == NULL || lines->lines == NULL)
  {
    XY_err_code = XY_ERR_LINES_INVALID;
    return false;
  }

  i32 c = XY_cos(angle);
  i32 s = XY_sin(angle);

  /* Screen Y points down, so +y*sin / -x*sin makes positive angles counter-clockwise on screen. */
  for (int i = 0; i < lines->count; i++)
  {
    XY_line* l = &lines->lines[i];
    i32 x1 = XY_mult(l->x1, c) + XY_mult(l->y1, s);
    i32 y1 = XY_mult(l->y1, c) - XY_mult(l->x1, s);
    i32 x2 = XY_mult(l->x2, c) + XY_mult(l->y2, s);
    i32 y2 = XY_mult(l->y2, c) - XY_mult(l->x2, s);
    l->x1 = x1;
    l->y1 = y1;
    l->x2 = x2;
    l->y2 = y2;
  }

  return true;
}

bool
XY_free_lines(XY_lines* lines)
{
  if (lines == NULL)
  {
    XY_err_code = XY_ERR_LINES_INVALID;
    return false;
  }

  lines->count = 0;
  lines->max = 0;
  if (lines->lines != NULL)
  {
    free(lines->lines);
    lines->lines = NULL;
  }
  return true;
}

bool
XY_draw_lines(XY_lines* lines)
{
  if (lines == NULL || lines->lines == NULL)
  {
    XY_err_code = XY_ERR_LINES_INVALID;
    return false;
  }

  for (int i = 0; i < lines->count; i++)
  {
    XY_draw_one_line(lines->lines[i]);
  }

  return true;
}

void
XY_draw_one_line(XY_line line)
{
  XY_draw_line(line.x1, line.y1, line.x2, line.y2, line.color, line.thickness);
}

void
XY_draw_line(i32 x1, i32 y1, i32 x2, i32 y2, XY_color color, i32 thickness)
{
  int sx1 = 0;
  int sy1 = 0;
  int sx2 = 0;
  int sy2 = 0;

  if ((color & 0xff) == 0 || thickness < XY_FIXED_ONE)
  {
    return; /* Fully transparent or thickness < 1.0 ! */
  }

  XY_canvas_to_screen(x1, y1, &sx1, &sy1);
  XY_canvas_to_screen(x2, y2, &sx2, &sy2);

  /* Thickness is in screen pixels: draw that many 1-pixel lines side by side along the minor axis. */
  int count = thickness >> XY_FIXED_SHIFT;
  bool x_major = abs(sx2 - sx1) >= abs(sy2 - sy1);

  for (int offset = -(count - 1) / 2; offset <= count / 2; offset++)
  {
    int ox = x_major ? 0 : offset;
    int oy = x_major ? offset : 0;
    i32 fsx1 = (sx1 + ox) << XY_FIXED_SHIFT;
    i32 fsy1 = (sy1 + oy) << XY_FIXED_SHIFT;
    i32 fsx2 = (sx2 + ox) << XY_FIXED_SHIFT;
    i32 fsy2 = (sy2 + oy) << XY_FIXED_SHIFT;

    if (XY_antialias)
    {
      if (XY_gamma_correction)
      {
        XY_draw_line_xiaolinwu(fsx1, fsy1, fsx2, fsy2, color, XY_gamma_screen_to_linear_2_2, XY_gamma_linear_to_screen_2_2);
      }
      else
      {
        XY_draw_line_xiaolinwu(fsx1, fsy1, fsx2, fsy2, color, NULL, NULL);
      }
    }
    else
    {
      XY_draw_line_bresenham(fsx1, fsy1, fsx2, fsy2, color);
    }

    XY_add_dirty_rect(sx1 + ox, sy1 + oy, sx2 + ox + 1, sy2 + oy + 1);
  }
}

void
XY_draw_line_xiaolinwu(i32 fsx1, i32 fsy1, i32 fsx2, i32 fsy2, XY_color color, u16* gamma_s2l, u8* gamma_l2s)
{
  u32 sdlcolor = XY_color_to_sdl_color(color);

  if (SDL_MUSTLOCK(XY_screen))
  {
    SDL_LockSurface(XY_screen);
  }

  u8 alph = (color & 0xff);
  i32 fixed_alph = (alph << XY_FIXED_SHIFT) / 255;

  i32 dx = fsx2 - fsx1;
  i32 dy = fsy2 - fsy1;

  if (abs(dx) > abs(dy))
  {
    /* "Horizontal" lines */
    if (fsx2 < fsx1)
    {
      i32 ftmp = fsx1;
      fsx1 = fsx2;
      fsx2 = ftmp;

      ftmp = fsy1;
      fsy1 = fsy2;
      fsy2 = ftmp;
    }

    i32 gradient = XY_div(dy, dx);

    /* First endpoint */
    i32 xend = XY_round(fsx1);

    i32 yend = fsy1 + XY_mult(gradient, xend - fsx1);
    i32 xgap = XY_rfpart(fsx1 + XY_FIXED_HALF);
    i32 xpxl1 = xend >> XY_FIXED_SHIFT;
    i32 ypxl1 = XY_ipart(yend) >> XY_FIXED_SHIFT;

    i32 brightness1 = XY_mult(XY_rfpart(yend), xgap);
    i32 brightness2 = XY_mult(XY_fpart(yend), xgap);

    putpixel(XY_screen, xpxl1, ypxl1, sdlcolor, XY_mult(brightness1, fixed_alph), gamma_s2l, gamma_l2s);
    putpixel(XY_screen, xpxl1, ypxl1 + 1, sdlcolor, XY_mult(brightness2, fixed_alph), gamma_s2l, gamma_l2s);

    i32 intery = yend + gradient;

    /* Second endpoint */
    xend = XY_round(fsx2);

    yend = fsy2 + XY_mult(gradient, xend - fsx2);
    xgap = XY_fpart(fsx2 + XY_FIXED_HALF);
    i32 xpxl2 = xend >> XY_FIXED_SHIFT;
    i32 ypxl2 = XY_ipart(yend) >> XY_FIXED_SHIFT;

    brightness1 = XY_mult(XY_rfpart(yend), xgap);
    brightness2 = XY_mult(XY_fpart(yend), xgap);

    putpixel(XY_screen, xpxl2, ypxl2, sdlcolor, XY_mult(brightness1, fixed_alph), gamma_s2l, gamma_l2s);
    putpixel(XY_screen, xpxl2, ypxl2 + 1, sdlcolor, XY_mult(brightness2, fixed_alph), gamma_s2l, gamma_l2s);

    /* Main loop */
    for (i32 x = xpxl1 + 1; x < xpxl2; x++)
    {
      brightness1 = XY_rfpart(intery);
      brightness2 = XY_fpart(intery);

      putpixel(XY_screen, x, XY_ipart(intery) >> XY_FIXED_SHIFT, sdlcolor, XY_mult(brightness1, fixed_alph), gamma_s2l, gamma_l2s);
      putpixel(XY_screen, x, (XY_ipart(intery) >> XY_FIXED_SHIFT) + 1, sdlcolor, XY_mult(brightness2, fixed_alph), gamma_s2l, gamma_l2s);

      intery += gradient;
    }
  }
  else
  {
    /* "Vertical" lines */
    if (fsy2 < fsy1)
    {
      i32 ftmp = fsx1;
      fsx1 = fsx2;
      fsx2 = ftmp;

      ftmp = fsy1;
      fsy1 = fsy2;
      fsy2 = ftmp;
    }

    i32 gradient = XY_div(dx, dy);

    /* First endpoint */
    i32 yend = XY_round(fsy1);

    i32 xend = fsx1 + XY_mult(gradient, yend - fsy1);
    i32 ygap = XY_rfpart(fsy1 + XY_FIXED_HALF);
    i32 xpxl1 = XY_ipart(xend) >> XY_FIXED_SHIFT;
    i32 ypxl1 = yend >> XY_FIXED_SHIFT;

    i32 brightness1 = XY_mult(XY_rfpart(xend), ygap);
    i32 brightness2 = XY_mult(XY_fpart(xend), ygap);

    putpixel(XY_screen, xpxl1, ypxl1, sdlcolor, XY_mult(brightness1, fixed_alph), gamma_s2l, gamma_l2s);
    putpixel(XY_screen, xpxl1 + 1, ypxl1, sdlcolor, XY_mult(brightness2, fixed_alph), gamma_s2l, gamma_l2s);

    i32 interx = xend + gradient;

    /* Second endpoint */
    yend = XY_round(fsy2);

    xend = fsx2 + XY_mult(gradient, yend - fsy2);
    ygap = XY_fpart(fsy2 + XY_FIXED_HALF);
    i32 xpxl2 = XY_ipart(xend) >> XY_FIXED_SHIFT;
    i32 ypxl2 = yend >> XY_FIXED_SHIFT;

    brightness1 = XY_mult(XY_rfpart(xend), ygap);
    brightness2 = XY_mult(XY_fpart(xend), ygap);

    putpixel(XY_screen, xpxl2, ypxl2, sdlcolor, XY_mult(brightness1, fixed_alph), gamma_s2l, gamma_l2s);
    putpixel(XY_screen, xpxl2 + 1, ypxl2, sdlcolor, XY_mult(brightness2, fixed_alph), gamma_s2l, gamma_l2s);

    /* Main loop */
    for (i32 y = ypxl1 + 1; y < ypxl2; y++)
    {
      brightness1 = XY_rfpart(interx);
      brightness2 = XY_fpart(interx);

      putpixel(XY_screen, XY_ipart(interx) >> XY_FIXED_SHIFT, y, sdlcolor, XY_mult(brightness1, fixed_alph), gamma_s2l, gamma_l2s);
      putpixel(XY_screen, (XY_ipart(interx) >> XY_FIXED_SHIFT) + 1, y, sdlcolor, XY_mult(brightness2, fixed_alph), gamma_s2l, gamma_l2s);

      interx += gradient;
    }
  }

  if (SDL_MUSTLOCK(XY_screen))
  {
    SDL_UnlockSurface(XY_screen);
  }
}

static int
XY_outcode(i32 x, i32 y, i32 xmin, i32 ymin, i32 xmax, i32 ymax)
{
  return (x < xmin) | (x > xmax) << 1 | (y < ymin) << 2 | (y > ymax) << 3;
}

/* Cohen-Sutherland: clips the segment to the inclusive rectangle, false if it lies entirely outside. */
bool
XY_clip(i32* x1, i32* y1, i32* x2, i32* y2, i32 xmin, i32 ymin, i32 xmax, i32 ymax)
{
  for (;;)
  {
    int c1 = XY_outcode(*x1, *y1, xmin, ymin, xmax, ymax);
    int c2 = XY_outcode(*x2, *y2, xmin, ymin, xmax, ymax);
    if ((c1 | c2) == 0)
    {
      return true;
    }
    if ((c1 & c2) != 0)
    {
      return false;
    }

    /* f64 so the products can't overflow. */
    f64 dx = (f64)*x2 - *x1;
    f64 dy = (f64)*y2 - *y1;
    int c = c1 != 0 ? c1 : c2;
    i32* px = c1 != 0 ? x1 : x2;
    i32* py = c1 != 0 ? y1 : y2;
    if (c & 1)
    {
      *py = (i32)(*y1 + dy * (xmin - (f64)*x1) / dx);
      *px = xmin;
    }
    else if (c & 2)
    {
      *py = (i32)(*y1 + dy * (xmax - (f64)*x1) / dx);
      *px = xmax;
    }
    else if (c & 4)
    {
      *px = (i32)(*x1 + dx * (ymin - (f64)*y1) / dy);
      *py = ymin;
    }
    else
    {
      *px = (i32)(*x1 + dx * (ymax - (f64)*y1) / dy);
      *py = ymax;
    }
  }
}

void
XY_draw_line_bresenham(i32 fsx1, i32 fsy1, i32 fsx2, i32 fsy2, XY_color color)
{
  u32 sdlcolor = XY_color_to_sdl_color(color);
  i32 alph = ((color & 0xff) << XY_FIXED_SHIFT) / 255;
  i32 dx = fsx2 - fsx1;
  i32 m = dx != 0 ? XY_div(fsy2 - fsy1, dx) : 0;
  i32 b = fsy1 - XY_mult(m, fsx1);
  int ymax = XY_screen->h - 1;

  /* Clip the line the loop really walks (XY_mult() truncates m), with a one pixel margin so no on-screen column is lost. */
  i32 cx1 = fsx1;
  i32 cy1 = fsy1;
  i32 cx2 = fsx2;
  i32 cy2 = dx != 0 ? XY_mult(m, fsx2) + b : fsy2;
  if (!XY_clip(&cx1, &cy1, &cx2, &cy2, -XY_FIXED_ONE, -XY_FIXED_ONE, (XY_screen->w + 1) * XY_FIXED_ONE, (ymax + 2) * XY_FIXED_ONE))
  {
    return;
  }

  if (SDL_MUSTLOCK(XY_screen))
  {
    SDL_LockSurface(XY_screen);
  }

  if (dx != 0)
  {
    i32 lo = (((cx1 < cx2 ? cx1 : cx2) >> XY_FIXED_SHIFT) - 1) * XY_FIXED_ONE;
    i32 hi = (((cx1 < cx2 ? cx2 : cx1) >> XY_FIXED_SHIFT) + 2) * XY_FIXED_ONE;

    if (dx > 0)
    {
      dx = XY_FIXED_ONE;
      fsx1 = fsx1 > lo ? fsx1 : lo;
      fsx2 = fsx2 < hi ? fsx2 : hi;
    }
    else
    {
      dx = -XY_FIXED_ONE;
      fsx1 = fsx1 < hi ? fsx1 : hi;
      fsx2 = fsx2 > lo ? fsx2 : lo;
    }

    while (fsx1 != fsx2)
    {
      fsy1 = XY_mult(m, fsx1) + b;
      fsy2 = XY_mult(m, fsx1 + dx) + b;

      int ylo = (fsy1 < fsy2 ? fsy1 : fsy2) >> XY_FIXED_SHIFT;
      int yhi = (fsy1 < fsy2 ? fsy2 : fsy1) >> XY_FIXED_SHIFT;
      for (int y = ylo > 0 ? ylo : 0; y <= yhi && y <= ymax; y++)
      {
        putpixel(XY_screen, fsx1 >> XY_FIXED_SHIFT, y, sdlcolor, alph, NULL, NULL);
      }

      fsx1 = fsx1 + dx;
    }
  }
  else
  {
    int ylo = (fsy1 < fsy2 ? fsy1 : fsy2) >> XY_FIXED_SHIFT;
    int yhi = (fsy1 < fsy2 ? fsy2 : fsy1) >> XY_FIXED_SHIFT;
    for (int y = ylo > 0 ? ylo : 0; y <= yhi && y <= ymax; y++)
    {
      putpixel(XY_screen, fsx1 >> XY_FIXED_SHIFT, y, sdlcolor, alph, NULL, NULL);
    }
  }

  if (SDL_MUSTLOCK(XY_screen))
  {
    SDL_UnlockSurface(XY_screen);
  }
}

/* Kept as a real function so the exported symbol and its address stay valid. */
void
XY_draw_point(i32 x, i32 y, XY_color color, i32 thickness)
{
  XY_draw_line(x, y, x, y, color, thickness);
}

i32
XY_cos(int degrees)
{
  while (degrees >= 360)
  {
    degrees -= 360;
  }
  while (degrees < 0)
  {
    degrees += 360;
  }

  if (degrees < 90)
  {
    return XY_trig[degrees];
  }

  else if (degrees <= 180)
  {
    return -XY_trig[180 - degrees];
  }

  else if (degrees <= 270)
  {
    return -XY_trig[degrees - 180];
  }

  else
  {
    return XY_trig[360 - degrees];
  }
}

i32
XY_screenx_to_canvasx(int sx)
{
  return (sx * XY_canvasw) / XY_screen->w;
}

i32
XY_screeny_to_canvasy(int sy)
{
  return (sy * XY_canvash) / XY_screen->h;
}

void
XY_screen_to_canvas(int sx, int sy, i32* cx, i32* cy)
{
  *cx = XY_screenx_to_canvasx(sx);
  *cy = XY_screeny_to_canvasy(sy);
}

int
XY_canvasx_to_screenx(i32 cx)
{
  return ((cx >> XY_FIXED_SHIFT_HALF) * XY_screen->w) / (XY_canvasw >> XY_FIXED_SHIFT_HALF);
}

int
XY_canvasy_to_screeny(i32 cy)
{
  return ((cy >> XY_FIXED_SHIFT_HALF) * XY_screen->h) / (XY_canvash >> XY_FIXED_SHIFT_HALF);
}

void
XY_canvas_to_screen(i32 cx, i32 cy, int* sx, int* sy)
{
  *sx = XY_canvasx_to_screenx(cx);
  *sy = XY_canvasy_to_screeny(cy);
}

int
XY_get_screenw(void)
{
  return XY_screen->w;
}

int
XY_get_screenh(void)
{
  return XY_screen->h;
}

void
putpixel_16(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s)
{
  (void)gamma_s2l;
  (void)gamma_l2s;
  u8* p = (u8*)surface->pixels + y * surface->pitch + x * 2;

  if (x < 0 || y < 0 || x >= surface->w || y >= surface->h || alph == 0)
  {
    return;
  }

  *(u16*)p = pixel;
}

void
putpixel_24(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s)
{
  (void)gamma_s2l;
  (void)gamma_l2s;
  u8* p = (u8*)surface->pixels + y * surface->pitch + x * 3;

  if (x < 0 || y < 0 || x >= surface->w || y >= surface->h || alph == 0)
  {
    return;
  }

  if (SDL_BYTEORDER == SDL_BIG_ENDIAN)
  {
    p[0] = (pixel >> 16) & 0xff;
    p[1] = (pixel >> 8) & 0xff;
    p[2] = pixel & 0xff;
  }
  else
  {
    p[0] = pixel & 0xff;
    p[1] = (pixel >> 8) & 0xff;
    p[2] = (pixel >> 16) & 0xff;
  }
}

void
putpixel_32(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s)
{
  (void)gamma_s2l;
  (void)gamma_l2s;
  u8* p = (u8*)surface->pixels + y * surface->pitch + x * 4;

  if (x < 0 || y < 0 || x >= surface->w || y >= surface->h || alph == 0)
  {
    return;
  }

  *(u32*)p = pixel;
}

void
blend(u8* dest_r, u8* dest_g, u8* dest_b, u8 src1_r, u8 src1_g, u8 src1_b, u8 src2_r, u8 src2_g, u8 src2_b, i32 alpha, u16* gamma_s2l, u8* gamma_l2s)
{
  i32 antialpha = XY_FIXED_ONE - alpha;

  if (gamma_s2l == NULL || gamma_l2s == NULL)
  {
    *dest_r = ((i32)(src1_r * alpha) + (i32)(src2_r * antialpha)) >> XY_FIXED_SHIFT;
    *dest_g = ((i32)(src1_g * alpha) + (i32)(src2_g * antialpha)) >> XY_FIXED_SHIFT;
    *dest_b = ((i32)(src1_b * alpha) + (i32)(src2_b * antialpha)) >> XY_FIXED_SHIFT;
  }
  else
  {
    *dest_r = gamma_l2s[(XY_mult(gamma_s2l[src2_r], antialpha) + XY_mult(gamma_s2l[src1_r], alpha))];
    *dest_g = gamma_l2s[(XY_mult(gamma_s2l[src2_g], antialpha) + XY_mult(gamma_s2l[src1_g], alpha))];
    *dest_b = gamma_l2s[(XY_mult(gamma_s2l[src2_b], antialpha) + XY_mult(gamma_s2l[src1_b], alpha))];
  }
}

void
putpixel_fakea_16(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s)
{
  u8* p = (u8*)surface->pixels + y * surface->pitch + x * 2;
  u8 r1 = 0;
  u8 g1 = 0;
  u8 b1 = 0;
  u8 r = 0;
  u8 g = 0;
  u8 b = 0;

  if (x < 0 || y < 0 || x >= surface->w || y >= surface->h)
  {
    return;
  }

  if (alph == 0)
  {
    return;
  }
  else if (alph < XY_FIXED_ONE)
  {
    SDL_GetRGB(pixel, surface->format, &r1, &g1, &b1);

    blend(&r, &g, &b, r1, g1, b1, XY_background_r, XY_background_g, XY_background_b, alph, gamma_s2l, gamma_l2s);

    pixel = SDL_MapRGB(surface->format, r, g, b);
  }

  *(u16*)p = pixel;
}

void
putpixel_fakea_24(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s)
{
  u8* p = (u8*)surface->pixels + y * surface->pitch + x * 3;
  u8 r1 = 0;
  u8 g1 = 0;
  u8 b1 = 0;
  u8 r = 0;
  u8 g = 0;
  u8 b = 0;

  if (x < 0 || y < 0 || x >= surface->w || y >= surface->h)
  {
    return;
  }

  if (alph == 0)
  {
    return;
  }
  else if (alph < XY_FIXED_ONE)
  {
    SDL_GetRGB(pixel, surface->format, &r1, &g1, &b1);

    blend(&r, &g, &b, r1, g1, b1, XY_background_r, XY_background_g, XY_background_b, alph, gamma_s2l, gamma_l2s);

    pixel = SDL_MapRGB(surface->format, r, g, b);
  }

  if (SDL_BYTEORDER == SDL_BIG_ENDIAN)
  {
    p[0] = (pixel >> 16) & 0xff;
    p[1] = (pixel >> 8) & 0xff;
    p[2] = pixel & 0xff;
  }
  else
  {
    p[0] = pixel & 0xff;
    p[1] = (pixel >> 8) & 0xff;
    p[2] = (pixel >> 16) & 0xff;
  }
}

void
putpixel_fakea_32(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s)
{
  u8* p = (u8*)surface->pixels + y * surface->pitch + x * 4;
  u8 r1 = 0;
  u8 g1 = 0;
  u8 b1 = 0;
  u8 r = 0;
  u8 g = 0;
  u8 b = 0;

  if (x < 0 || y < 0 || x >= surface->w || y >= surface->h)
  {
    return;
  }

  if (alph == 0)
  {
    return;
  }
  else if (alph < XY_FIXED_ONE)
  {
    SDL_GetRGB(pixel, surface->format, &r1, &g1, &b1);

    blend(&r, &g, &b, r1, g1, b1, XY_background_r, XY_background_g, XY_background_b, alph, gamma_s2l, gamma_l2s);

    pixel = SDL_MapRGB(surface->format, r, g, b);
  }

  *(u32*)p = pixel;
}

void
putpixel_reala_16(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s)
{
  u8* p = (u8*)surface->pixels + y * surface->pitch + x * 2;
  u8 r1 = 0;
  u8 g1 = 0;
  u8 b1 = 0;
  u8 r2 = 0;
  u8 g2 = 0;
  u8 b2 = 0;
  u8 r = 0;
  u8 g = 0;
  u8 b = 0;

  if (x < 0 || y < 0 || x >= surface->w || y >= surface->h)
  {
    return;
  }

  if (alph == 0)
  {
    return;
  }
  else if (alph < XY_FIXED_ONE)
  {
    u32 oldpixel = *(u16*)p;

    SDL_GetRGB(pixel, surface->format, &r1, &g1, &b1);
    SDL_GetRGB(oldpixel, surface->format, &r2, &g2, &b2);

    blend(&r, &g, &b, r1, g1, b1, r2, g2, b2, alph, gamma_s2l, gamma_l2s);

    pixel = SDL_MapRGB(surface->format, r, g, b);
  }

  *(u16*)p = pixel;
}

void
putpixel_reala_24(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s)
{
  u8* p = (u8*)surface->pixels + y * surface->pitch + x * 3;
  u8 r1 = 0;
  u8 g1 = 0;
  u8 b1 = 0;
  u8 r2 = 0;
  u8 g2 = 0;
  u8 b2 = 0;
  u8 r = 0;
  u8 g = 0;
  u8 b = 0;

  if (x < 0 || y < 0 || x >= surface->w || y >= surface->h)
  {
    return;
  }

  if (alph == 0)
  {
    return;
  }
  else if (alph < XY_FIXED_ONE)
  {
    u32 oldpixel = 0;
    if (SDL_BYTEORDER == SDL_BIG_ENDIAN)
    {
      oldpixel = (p[0] << 16) | (p[1] << 8) | p[2];
    }
    else
    {
      oldpixel = (p[2] << 16) | (p[1] << 8) | p[0];
    }

    SDL_GetRGB(pixel, surface->format, &r1, &g1, &b1);
    SDL_GetRGB(oldpixel, surface->format, &r2, &g2, &b2);

    blend(&r, &g, &b, r1, g1, b1, r2, g2, b2, alph, gamma_s2l, gamma_l2s);

    pixel = SDL_MapRGB(surface->format, r, g, b);
  }

  if (SDL_BYTEORDER == SDL_BIG_ENDIAN)
  {
    p[0] = (pixel >> 16) & 0xff;
    p[1] = (pixel >> 8) & 0xff;
    p[2] = pixel & 0xff;
  }
  else
  {
    p[0] = pixel & 0xff;
    p[1] = (pixel >> 8) & 0xff;
    p[2] = (pixel >> 16) & 0xff;
  }
}

void
putpixel_reala_32(SDL_Surface* surface, int x, int y, u32 pixel, i32 alph, u16* gamma_s2l, u8* gamma_l2s)
{
  u8* p = (u8*)surface->pixels + y * surface->pitch + x * 4;
  u8 r1 = 0;
  u8 g1 = 0;
  u8 b1 = 0;
  u8 r2 = 0;
  u8 g2 = 0;
  u8 b2 = 0;
  u8 r = 0;
  u8 g = 0;
  u8 b = 0;

  if (x < 0 || y < 0 || x >= surface->w || y >= surface->h)
  {
    return;
  }

  if (alph == 0)
  {
    return;
  }
  else if (alph < 255)
  {
    u32 oldpixel = *(u32*)p;

    SDL_GetRGB(pixel, surface->format, &r1, &g1, &b1);
    SDL_GetRGB(oldpixel, surface->format, &r2, &g2, &b2);

    blend(&r, &g, &b, r1, g1, b1, r2, g2, b2, alph, gamma_s2l, gamma_l2s);

    pixel = SDL_MapRGB(surface->format, r, g, b);
  }

  *(u32*)p = pixel;
}

/* Get a pixel: */
u32
getpixel_16(SDL_Surface* surface, int x, int y)
{
  /* get the X/Y values within the bounds of this surface */
  if ((unsigned)x > (unsigned)surface->w - 1u)
  {
    x = (x < 0) ? 0 : surface->w - 1;
  }
  if ((unsigned)y > (unsigned)surface->h - 1u)
  {
    y = (y < 0) ? 0 : surface->h - 1;
  }

  /* Set a pointer to the exact location in memory of the pixel
     in question: */

  /* Start at top of RAM, go down Y lines, go in X pixels */
  u8* p = (u8*)(((u8*)surface->pixels) + (y * surface->pitch) + (x * 2));

  /* Return the correctly-sized piece of data containing the
   * pixel's value (an 8-bit palette value, or a 16-, 24- or 32-bit
   * RGB value) */

  return *(u16*)p;
}

/* Get a pixel: */
u32
getpixel_24(SDL_Surface* surface, int x, int y)
{
  /* get the X/Y values within the bounds of this surface */
  if ((unsigned)x > (unsigned)surface->w - 1u)
  {
    x = (x < 0) ? 0 : surface->w - 1;
  }
  if ((unsigned)y > (unsigned)surface->h - 1u)
  {
    y = (y < 0) ? 0 : surface->h - 1;
  }

  /* Set a pointer to the exact location in memory of the pixel
     in question: */

  /* Start at top of RAM, go down Y lines, go in X pixels */
  u8* p = (u8*)(((u8*)surface->pixels) + (y * surface->pitch) + (x * 3));

  /* Return the correctly-sized piece of data containing the
   * pixel's value (an 8-bit palette value, or a 16-, 24- or 32-bit
   * RGB value) */

  /* Depending on the byte-order, it could be stored RGB or BGR! */

  if (SDL_BYTEORDER == SDL_BIG_ENDIAN)
  {
    return p[0] << 16 | p[1] << 8 | p[2];
  }

  return p[0] | p[1] << 8 | p[2] << 16;
}

/* Get a pixel: */
u32
getpixel_32(SDL_Surface* surface, int x, int y)
{
  /* get the X/Y values within the bounds of this surface */
  if ((unsigned)x > (unsigned)surface->w - 1u)
  {
    x = (x < 0) ? 0 : surface->w - 1;
  }
  if ((unsigned)y > (unsigned)surface->h - 1u)
  {
    y = (y < 0) ? 0 : surface->h - 1;
  }

  /* Set a pointer to the exact location in memory of the pixel
     in question: */

  /* Start at top of RAM, go down Y lines, go in X pixels */
  u8* p = (u8*)(((u8*)surface->pixels) + (y * surface->pitch) + (x * 4));

  /* Return the correctly-sized piece of data containing the
   * pixel's value (an 8-bit palette value, or a 16-, 24- or 32-bit
   * RGB value) */

  return *(u32*)p; /* 32-bit display */
}

void
XY_add_dirty_rect(int x1, int y1, int x2, int y2)
{
  if (XY_dirty_rects == NULL)
  {
    return;
  }

  if (XY_dirty_rect_count >= XY_dirty_rect_max)
  {
    /* Keep each old buffer until its realloc succeeds; only raise the max once all three grew. */
    int new_max = XY_dirty_rect_max + XY_DIRTY_RECT_STEP;

    /* realloc leaves the new part uninitialised, so each tail is zeroed. */
    SDL_Rect* grown = (SDL_Rect*)realloc(XY_dirty_rects, sizeof(SDL_Rect) * new_max);
    if (grown == NULL)
    {
      return;
    }
    memset(grown + XY_dirty_rect_max, 0, sizeof(SDL_Rect) * XY_DIRTY_RECT_STEP);
    XY_dirty_rects = grown;

    grown = (SDL_Rect*)realloc(XY_dirty_rects_erasure, sizeof(SDL_Rect) * new_max);
    if (grown == NULL)
    {
      return;
    }
    memset(grown + XY_dirty_rect_max, 0, sizeof(SDL_Rect) * XY_DIRTY_RECT_STEP);
    XY_dirty_rects_erasure = grown;

    grown = (SDL_Rect*)realloc(XY_dirty_rects_all, sizeof(SDL_Rect) * new_max * 2);
    if (grown == NULL)
    {
      return;
    }
    memset(grown + XY_dirty_rect_max * 2, 0, sizeof(SDL_Rect) * XY_DIRTY_RECT_STEP * 2);
    XY_dirty_rects_all = grown;

    XY_dirty_rect_max = new_max;
  }

  if (x1 <= x2)
  {
    x1 = x1 - 1;
    x2 = x2 + 1;
  }
  else
  {
    int tmp = x1;
    x1 = x2 - 1;
    x2 = tmp + 1;
  }

  if (y1 <= y2)
  {
    y1 = y1 - 1;
    y2 = y2 + 1;
  }
  else
  {
    int tmp = y1;
    y1 = y2 - 1;
    y2 = tmp + 1;
  }

  if (x1 < 0)
  {
    x1 = 0;
  }
  if (x1 >= XY_screen->w)
  {
    x1 = XY_screen->w - 1;
  }
  if (y1 < 0)
  {
    y1 = 0;
  }
  if (y1 >= XY_screen->h)
  {
    y1 = XY_screen->h - 1;
  }

  if (x2 < 0)
  {
    x2 = 0;
  }
  if (x2 >= XY_screen->w)
  {
    x2 = XY_screen->w - 1;
  }
  if (y2 < 0)
  {
    y2 = 0;
  }
  if (y2 >= XY_screen->h)
  {
    y2 = XY_screen->h - 1;
  }

  if (x2 - x1 + 1 == 0 || y2 - y1 + 1 == 0)
  {
    return;
  }

  XY_dirty_rects[XY_dirty_rect_count].x = x1;
  XY_dirty_rects[XY_dirty_rect_count].w = x2 - x1 + 1;

  XY_dirty_rects[XY_dirty_rect_count].y = y1;
  XY_dirty_rects[XY_dirty_rect_count].h = y2 - y1 + 1;

  XY_dirty_rect_count++;
}

void
XY_merge_dirty_rects(SDL_Rect* rects, int* cnt)
{
  bool done = false;

  do
  {
    done = true;

    for (int i = 0; i < (*cnt) - 1; i++)
    {
      for (int j = i + 1; j < *cnt; j++)
      {
        if (XY_rects_intersect(rects, i, j))
        {
          XY_rects_combine(rects, i, j);

          if (j < (*cnt) - 1)
          {
            memcpy(&rects[j], &rects[(*cnt) - 1], sizeof(SDL_Rect));
          }
          *cnt = (*cnt) - 1;
          /* Re-examine slot j (now holds the moved rect); grown i may hit earlier rects, so loop again. */
          j--;
          done = false;
        }
      }
    }
  } while (!done);
}

bool
XY_rects_intersect(SDL_Rect* rects, int r1, int r2)
{
  int left1 = rects[r1].x;
  int right1 = rects[r1].x + rects[r1].w - 1;
  int top1 = rects[r1].y;
  int bottom1 = rects[r1].y + rects[r1].h - 1;

  int left2 = rects[r2].x;
  int right2 = rects[r2].x + rects[r2].w - 1;
  int top2 = rects[r2].y;
  int bottom2 = rects[r2].y + rects[r2].h - 1;

  return !(left1 > right2 || right1 < left2 || top1 > bottom2 || bottom1 < top2);
}

void
XY_rects_combine(SDL_Rect* rects, int r1, int r2)
{
  int right1 = rects[r1].x + rects[r1].w - 1;
  int bottom1 = rects[r1].y + rects[r1].h - 1;

  int right2 = rects[r2].x + rects[r2].w - 1;
  int bottom2 = rects[r2].y + rects[r2].h - 1;

  if (rects[r2].x < rects[r1].x)
  {
    rects[r1].x = rects[r2].x;
  }

  if (right2 > right1)
  {
    right1 = right2;
  }

  rects[r1].w = right1 - rects[r1].x + 1;

  if (rects[r2].y < rects[r1].y)
  {
    rects[r1].y = rects[r2].y;
  }

  if (bottom2 > bottom1)
  {
    bottom1 = bottom2;
  }

  rects[r1].h = bottom1 - rects[r1].y + 1;
}

/* Whether (px,py) lies on segment (x1,y1)-(x2,y2), within 1/256 unit (XY_mult's precision) of the line. */
static bool
point_on_segment(i32 px, i32 py, i32 x1, i32 y1, i32 x2, i32 y2)
{
  if (px < (x1 < x2 ? x1 : x2) || px > (x1 > x2 ? x1 : x2) || py < (y1 < y2 ? y1 : y2) || py > (y1 > y2 ? y1 : y2))
  {
    return false;
  }

  i64 dx = (i64)x2 - x1;
  i64 dy = (i64)y2 - y1;
  i64 cross = dx * ((i64)py - y1) - dy * ((i64)px - x1);
  i64 tol = XY_FIXED_ONE >> 8;

  /* |dx| + |dy| stands in for the segment length (within a factor of sqrt 2) to avoid a square root */
  return llabs(cross) <= tol * (llabs(dx) + llabs(dy));
}

/* Based on Line-Line Intersection Method With C Code Sample
   Public Domain, 2006 by Darel Rex Finley
   http://www.alienryderflex.com/intersect/ */

bool
XY_lines_intersect(XY_line line1, XY_line line2, i32* intersect_x, i32* intersect_y, XY_intersection* result)
{
  i32 Ax = line1.x1;
  i32 Ay = line1.y1;
  i32 Bx = line1.x2;
  i32 By = line1.y2;

  i32 Cx = line2.x1;
  i32 Cy = line2.y1;
  i32 Dx = line2.x2;
  i32 Dy = line2.y2;

  if ((Ax == Bx && Ay == By) || (Cx == Dx && Cy == Dy))
  {
    /* A zero-length segment is a point: intersect only if it lies on the other one */
    bool a_is_point = Ax == Bx && Ay == By;
    i32 Px = a_is_point ? Ax : Cx;
    i32 Py = a_is_point ? Ay : Cy;
    bool hit = a_is_point ? point_on_segment(Px, Py, Cx, Cy, Dx, Dy) : point_on_segment(Px, Py, Ax, Ay, Bx, By);

    if (hit && intersect_x != NULL)
    {
      *intersect_x = Px;
    }
    if (hit && intersect_y != NULL)
    {
      *intersect_y = Py;
    }
    if (result != NULL)
    {
      *result = hit ? XY_INTERSECTION_INTERSECTING : XY_INTERSECTION_NONE;
    }
    return hit;
  }

  if ((Ax == Cx && Ay == Cy) || (Bx == Cx && By == Cy) || (Ax == Dx && Ay == Dy) || (Bx == Dx && By == Dy))
  {
    bool shared_a = (Ax == Cx && Ay == Cy) || (Ax == Dx && Ay == Dy);
    if (intersect_x != NULL)
    {
      *intersect_x = shared_a ? Ax : Bx;
    }
    if (intersect_y != NULL)
    {
      *intersect_y = shared_a ? Ay : By;
    }
    if (result != NULL)
    {
      *result = XY_INTERSECTION_ENDPOINT;
    }
    return true;
  }

  /* Step 1: Translate the system so that point A is in the origin */
  Bx -= Ax;
  By -= Ay;
  Cx -= Ax;
  Cy -= Ay;
  Dx -= Ax;
  Dy -= Ay;

  /* Discover the length of segment A-B */
  i32 distAB = XY_sqrt(XY_mult(Bx, Bx) + XY_mult(By, By));

  /* Step 2: Rotate the system so that point B is on the positive X axis */
  i32 theCos = XY_div(Bx, distAB);
  i32 theSin = XY_div(By, distAB);

  i32 newX = XY_mult(Cx, theCos) + XY_mult(Cy, theSin);
  Cy = XY_mult(Cy, theCos) - XY_mult(Cx, theSin);
  Cx = newX;

  newX = XY_mult(Dx, theCos) + XY_mult(Dy, theSin);
  Dy = XY_mult(Dy, theCos) - XY_mult(Dx, theSin);
  Dx = newX;

  if ((Cy < 0 && Dy < 0) || (Cy >= 0 && Dy >= 0))
  {
    /* Fail if segment C-D doesn't cross line A-B */
    if (result != NULL)
    {
      *result = XY_INTERSECTION_NONE;
    }
    return false;
  }

  /* Step 3: Discover the position of the intersection point along line A-B */
  i32 ABpos = Dx + XY_div(XY_mult(Cx - Dx, Dy), Dy - Cy);

  if (ABpos < 0 || ABpos > distAB)
  {
    /* Fail if segment C-D crosses line A-B outside of segment A-B */
    if (result != NULL)
    {
      *result = XY_INTERSECTION_NONE;
    }
    return false;
  }

  /* Step 4: Apply the discovered position to line A-B in the original
     coordinate system */

  if (intersect_x != NULL)
  {
    *intersect_x = Ax + XY_mult(ABpos, theCos);
  }

  if (intersect_y != NULL)
  {
    *intersect_y = Ay + XY_mult(ABpos, theSin);
  }

  if (result != NULL)
  {
    *result = XY_INTERSECTION_INTERSECTING;
  }

  return true;
}

/* Based on 'Doing It Fast'
   By Bob Pendleton, 1993, 1997
   http://gameprogrammer.com/4-fixed.html
   Added 'oldroot' hack to avoid infinite loop -bjk 2009.10.09 */

i32
XY_sqrt(i32 i)
{
  if (i < XY_FIXED_ONE)
  {
    return 0;
  }

  i32 root = i;
  i32 next = i >> 2;
  i32 oldroot = 0;

  do
  {
    oldroot = root;

    root = next;
    next = (next + XY_div(i, next)) >> 1;
  } while (root != next && oldroot != next);

  return root;
}

bool
XY_line_groups_intersect(XY_lines* lines1, XY_lines* lines2)
{
  if (lines1 == NULL || lines1->count == 0 || lines1->lines == NULL || lines2 == NULL || lines2->count == 0 || lines2->lines == NULL)
  {
    return false;
  }

  for (int i = 0; i < lines1->count; i++)
  {
    for (int j = 0; j < lines2->count; j++)
    {
      if (XY_lines_intersect(lines1->lines[i], lines2->lines[j], NULL, NULL, NULL))
      {
        return true;
      }
    }
  }

  return false;
}
