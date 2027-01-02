/* stat() is replaced by one that succeeds where it should fail with ELOOP.
   Case 3 of stat04 in symlink01.c must notice that.  */
#include <errno.h>
#include <sys/stat.h>

static int
broken_stat (const char *path, struct stat *st)
{
  int r = stat (path, st);
  return r == -1 && errno == ELOOP ? 0 : r;
}

#define main symlink01_main
#define stat(path, st) broken_stat (path, st)
#include "/src/winsup/testsuite/winsup.api/ltp/symlink01.c"
#undef main
#include "run.h"

int
main (void)
{
  int passed = 0, n = run ("stat04", &passed);
  printf ("%s: stat() never fails with ELOOP, and %d of %d cases of stat04 pass, expected 2 of 3\n",
	  passed == 3 ? "BUG" : "ok", passed, n);
}
