/*
  pixeltest.c

  Non-interactive check that drawing a fully opaque pixel stores the
  colour unchanged. Exits non-zero on failure.
*/

#include <crtxy.h>

#include "types.h"
#include <stdio.h>

/* Library internals, not in crtxy.h. */
extern uint16_t XY_gamma_screen_to_linear_2_2[256];
extern uint8_t XY_gamma_linear_to_screen_2_2[65536];
void putpixel_reala_16(SDL_Surface* surface, int x, int y, uint32_t pixel, i32 alph, uint16_t* gamma_s2l, uint8_t* gamma_l2s);

int
main(void)
{
  gamma_s2l_init();
  gamma_l2s_init();

  SDL_Surface* s = SDL_CreateRGBSurface(SDL_SWSURFACE, 1, 1, 16, 0xF800, 0x07E0, 0x001F, 0);
  if (s == NULL)
  {
    printf("FAIL: can't create surface: %s\n", SDL_GetError());
    return 1;
  }

  int fails = 0;
  for (uint32_t c = 0; c < 65536; c++)
  {
    *(uint16_t*)s->pixels = 0;
    putpixel_reala_16(s, 0, 0, c, XY_FIXED_ONE, XY_gamma_screen_to_linear_2_2, XY_gamma_linear_to_screen_2_2);
    if (*(uint16_t*)s->pixels != c)
    {
      fails++;
    }
  }

  SDL_FreeSurface(s);
  printf("%s (%d opaque 16-bit colours changed)\n", fails ? "FAIL" : "OK", fails);
  return fails != 0;
}
