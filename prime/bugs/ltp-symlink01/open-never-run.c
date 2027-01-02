/* symlink01.c, as the test suite runs it, never runs its tests of open().  */
#define main symlink01_main
#include "/src/winsup/testsuite/winsup.api/ltp/symlink01.c"
#undef main
#include "run.h"

int
main (void)
{
  int passed = 0, total = 0, size = sizeof test_objects / sizeof *test_objects;
  int n = run ("open01", &passed);
  get_tcs_info (NULL);
  printf ("%s: %d results of open01, expected at least 4; %d of %d entries of test_objects are looked at\n",
	  n >= 4 ? "ok" : "BUG", n, TST_TOTAL, size);
}
