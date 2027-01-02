/* symlink01.c reports that symlink() and readlink() refuse paths which are longer
   than PATH_MAX.  But its path has a component that is longer than NAME_MAX, and
   only that is refused.  This uses a path of the same length with short ones.  */
#define main symlink01_main
#include "/src/winsup/testsuite/winsup.api/ltp/symlink01.c"
#undef main
#include "run.h"

int
main (void)
{
  int passed = 0;
  run ("symlink01    5", &passed);
  run ("readlink01    3", &passed);

  char path[PATH_MAX + 2], buf[100];
  unlink ("/tmp/link");
  strcpy (path, "/tmp/");
  while (strlen (path) < PATH_MAX + 1 - 4 - 1)
    strcat (path, "./");
  while (strlen (path) < PATH_MAX + 1 - 4)
    strcat (path, "/");
  strcat (path, "link");
  int s = symlink ("x", path), r = readlink (path, buf, sizeof buf);
  printf ("%s: both cases %s, but with a path of %zd characters (PATH_MAX is %d) symlink() returned %d and readlink() %d, expected -1\n",
	  passed == 2 && s == 0 && r == 1 ? "BUG" : "ok",
	  passed == 2 ? "pass" : "don't pass", strlen (path), PATH_MAX, s, r);
  unlink ("/tmp/link");
}
