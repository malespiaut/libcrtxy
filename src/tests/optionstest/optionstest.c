/*
  optionstest.c

  Non-interactive checks of libcrtxy option parsing (files, env vars).
  Exits non-zero on failure.
*/

#include <crtxy.h>
#include <stdio.h>
#include <unistd.h>

static int fails = 0;

static void
check(bool ok, const char* what)
{
  if (!ok)
  {
    printf("FAIL: %s\n", what);
    fails++;
  }
}

static bool
load_file(const char* text, XY_options* opts)
{
  char fname[] = "/tmp/optionstest-XXXXXX";
  int fd = mkstemp(fname);
  FILE* f = fdopen(fd, "w");
  fputs(text, f);
  fclose(f);

  bool ok = XY_load_options_from_file(fname, opts, false);
  remove(fname);
  return ok;
}

int
main(void)
{
  alarm(10); /* turn a hang (e.g. an endless read loop) into a failure */

  XY_options opts = {};
  XY_default_options(&opts);
  check(load_file("crtxy-width=640\n", &opts) && opts.displayw == 640, "options file: known option is applied");

  XY_default_options(&opts);
  check(!load_file("crtxy-bogus=1\n", &opts), "options file: unknown option fails");
  check(XY_errcode() == XY_ERR_OPTION_UNKNOWN, "options file: unknown option sets XY_ERR_OPTION_UNKNOWN");

  /* fopen() succeeds on a directory but every fgets() fails without reaching EOF. */
  char dir[] = "/tmp/optionstest-dir-XXXXXX";
  mkdtemp(dir);
  XY_default_options(&opts);
  check(!XY_load_options_from_file(dir, &opts, false), "options file: read error fails instead of looping");
  rmdir(dir);

  XY_default_options(&opts);
  setenv("CRTXY_SCALING", "best", 1);
  check(XY_parse_envvars(&opts) && opts.scaling == XY_OPT_SCALE_BEST, "env var: CRTXY_SCALING=best is applied");
  unsetenv("CRTXY_SCALING");

  XY_default_options(&opts);
  XY_opt_alpha alpha = opts.alpha;
  setenv("CRTXY_FULLSCREEN", "optional", 1);
  check(XY_parse_envvars(&opts) && opts.fullscreen == XY_OPT_FULLSCREEN_REQUEST && opts.alpha == alpha, "env var: CRTXY_FULLSCREEN=optional sets fullscreen, not alpha");
  unsetenv("CRTXY_FULLSCREEN");

  printf("%s (%d failures)\n", fails ? "FAIL" : "OK", fails);
  return fails != 0;
}
