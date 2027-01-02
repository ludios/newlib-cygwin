/* rename() is replaced by one that leaves the old name of a symbolic link behind.
   Both cases of rename01 in symlink01.c must notice that.  */
#include <stdio.h>
#include <unistd.h>

static int
broken_rename (const char *from, const char *to)
{
  unlink (to);
  return link (from, to);
}

#define main symlink01_main
#define rename(from, to) broken_rename (from, to)
#include "/src/winsup/testsuite/winsup.api/ltp/symlink01.c"
#undef main
#include "run.h"

int
main (void)
{
  int passed = 0, n = run ("rename01", &passed);
  printf ("%s: rename() keeps the old link, and %d of %d cases of rename01 pass, expected 0 of 2\n",
	  passed ? "BUG" : "ok", passed, n);
}
