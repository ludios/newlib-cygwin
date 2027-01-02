/* glob() takes ^ at the beginning of brackets literally, while fnmatch() and
   Linux take it as !. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <glob.h>
#include <fnmatch.h>
#include <fcntl.h>
#include <unistd.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "globXXXXXX";
  mkdtemp (dir);
  chdir (dir);
  close (open ("a", O_CREAT | O_RDWR, 0666));
  close (open ("b", O_CREAT | O_RDWR, 0666));
  glob_t g;
  int ret = glob ("[^a]", 0, NULL, &g);
  const char *got = ret ? "" : g.gl_pathv[0];
  printf ("%s: glob (\"[^a]\") returned %d and \"%s\"; expected: 0 and \"b\"; fnmatch (\"[^a]\", \"b\") returned %d\n",
	  strcmp (got, "b") ? "BUG" : "ok", ret, got, fnmatch ("[^a]", "b", 0));
  unlink ("a");
  unlink ("b");
  chdir ("..");
  rmdir (dir);
  return 0;
}
