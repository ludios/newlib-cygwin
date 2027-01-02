/* GLOB_LIMIT allows one name more than gl_matchc says. */
#include <stdio.h>
#include <stdlib.h>
#include <glob.h>
#include <fcntl.h>
#include <unistd.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "globXXXXXX";
  mkdtemp (dir);
  chdir (dir);
  for (int i = 0; i < 3; i++)
    close (open ((char[]) { 'a' + i, 0 }, O_CREAT | O_RDWR, 0666));
  glob_t g;
  g.gl_matchc = 2;
  int ret = glob ("*", GLOB_LIMIT, NULL, &g);
  printf ("%s: glob (\"*\", GLOB_LIMIT) with gl_matchc = 2 and 3 files returned %d "
	  "and %zu names; expected: %d and 2\n",
	  ret == GLOB_NOSPACE && g.gl_pathc == 2 ? "ok" : "BUG", ret, g.gl_pathc, GLOB_NOSPACE);
  for (int i = 0; i < 3; i++)
    unlink ((char[]) { 'a' + i, 0 });
  chdir ("..");
  rmdir (dir);
  return 0;
}
