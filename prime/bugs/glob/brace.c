/* glob() with GLOB_BRACE cuts off the pattern at a brace without a partner. */
#include <stdio.h>
#include <string.h>
#include <glob.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>

static void
test (const char *pattern, int flags, int want, const char *name)
{
  glob_t g;
  int ret = glob (pattern, flags | GLOB_BRACE, NULL, &g);
  const char *got = ret || !g.gl_pathc ? "(nothing)" : g.gl_pathv[0];
  printf ("%s: glob (\"%s\", GLOB_BRACE%s) returned %d and \"%s\"; expected: %d and \"%s\"\n",
	  ret == want && !strcmp (got, name) ? "ok" : "BUG", pattern,
	  flags & GLOB_NOCHECK ? " | GLOB_NOCHECK" : "", ret, got, want, name);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "globXXXXXX";
  mkdtemp (dir);
  chdir (dir);
  close (open ("a", O_CREAT | O_RDWR, 0666));
  close (open ("a{b", O_CREAT | O_RDWR, 0666));
  test ("a{b", 0, 0, "a{b");
  test ("a{b*", 0, 0, "a{b");
  test ("a{c", 0, GLOB_NOMATCH, "(nothing)");
  test ("a{c", GLOB_NOCHECK, 0, "a{c");
  test ("{", GLOB_NOCHECK, 0, "{");
  unlink ("a");
  unlink ("a{b");
  chdir ("..");
  rmdir (dir);
  return 0;
}
