/* With GLOB_NOCHECK, glob() doesn't return the pattern itself. */
#include <stdio.h>
#include <string.h>
#include <glob.h>

static void
test (const char *pattern, int flags)
{
  glob_t g;
  int ret = glob (pattern, flags | GLOB_NOCHECK, NULL, &g);
  printf ("%s: glob (\"%s\", %sGLOB_NOCHECK) returned %d and \"%s\"%s; expected: 0 and \"%s\"\n",
	  !ret && !strcmp (g.gl_pathv[0], pattern) ? "ok" : "BUG", pattern,
	  flags & GLOB_BRACE ? "GLOB_BRACE | " : "", ret, ret ? "" : g.gl_pathv[0],
	  !ret && g.gl_pathc > 1 ? " ..." : "", pattern);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  test ("nonexistent\\*x", 0);
  test ("non\\existent", 0);
  test ("\\\\server\\share", 0);
  test ("nonexistent\\", 0);
  test ("nonexistent{x}", GLOB_BRACE);
  test ("nonexistent{x,y}", GLOB_BRACE);
  return 0;
}
