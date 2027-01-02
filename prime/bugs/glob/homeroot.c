/* With HOME=/, glob() expands "~/tmp" to "//tmp", a network server. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <glob.h>
#include <time.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setenv ("HOME", "/", 1);
  glob_t g;
  time_t t = time (NULL);
  int ret = glob ("~/tmp", GLOB_TILDE, NULL, &g);
  const char *got = ret ? "" : g.gl_pathv[0];
  printf ("%s: glob (\"~/tmp\", GLOB_TILDE) with HOME=/ returned %d and \"%s\" after %ld s; expected: 0 and \"/tmp\"\n",
	  ret ? "BUG" : "ok", ret, got, (long) (time (NULL) - t));
  ret = glob ("~/t*", GLOB_TILDE, NULL, &g);
  got = ret ? "" : g.gl_pathv[0];
  printf ("info: glob (\"~/t*\", GLOB_TILDE) with HOME=/ returned %d and \"%s\" after %ld s\n",
	  ret, got, (long) (time (NULL) - t));
  return 0;
}
