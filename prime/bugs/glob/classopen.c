/* glob() takes brackets literally if they contain "[:", "[." or "[=" without
   its end. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <glob.h>
#include <fnmatch.h>
#include <fcntl.h>
#include <unistd.h>

static void
test (const char *pattern, const char *name)
{
  glob_t g;
  int ret = glob (pattern, 0, NULL, &g);
  printf ("%s: glob (\"%s\") returned %d and \"%s\"; expected: 0 and \"%s\"; fnmatch () returned %d\n",
	  !ret && !strcmp (g.gl_pathv[0], name) ? "ok" : "BUG", pattern, ret,
	  ret ? "" : g.gl_pathv[0], name, fnmatch (pattern, name, 0));
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "globXXXXXX";
  mkdtemp (dir);
  chdir (dir);
  close (open ("x[1", O_CREAT | O_RDWR, 0666));
  close (open ("a=b", O_CREAT | O_RDWR, 0666));
  test ("x[[.]*", "x[1");
  test ("x[[:]1", "x[1");
  test ("a[[=]b", "a=b");
  test ("a[=[]b", "a=b");
  test ("a[=]b", "a=b");
  printf ("fnmatch: %d %d %d\n", fnmatch ("[", "[", 0), fnmatch ("[]", "[]", 0), fnmatch ("[[:a]", "a", 0));
  unlink ("x[1");
  unlink ("a=b");
  chdir ("..");
  rmdir (dir);
  return 0;
}
