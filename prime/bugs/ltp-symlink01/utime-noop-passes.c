/* utime() is replaced by one that changes nothing if the file exists.  Case 1 of
   utime01 in symlink01.c must notice that.  */
#include <unistd.h>
#include <utime.h>

static int
broken_utime (const char *path, const struct utimbuf *times)
{
  return access (path, F_OK);
}

#define main symlink01_main
#define utime(path, times) broken_utime (path, times)
#include "/src/winsup/testsuite/winsup.api/ltp/symlink01.c"
#undef main
#include "run.h"

int
main (void)
{
  int passed = 0, n = run ("utime01", &passed);
  printf ("%s: utime() does nothing, and %d of %d cases of utime01 pass, expected 2 of 3\n",
	  passed == 3 ? "BUG" : "ok", passed, n);
}
