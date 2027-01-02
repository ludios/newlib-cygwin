/* glob() with GLOB_BRACE returns 0 although nothing matches, so gl_pathv is
   NULL. It loses all other errors, too. */
#include <stdio.h>
#include <string.h>
#include <glob.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  glob_t g;
  memset (&g, 0, sizeof g);
  int ret = glob ("nonexistent.{c,h}", GLOB_BRACE, NULL, &g);
  printf ("%s: glob (\"nonexistent.{c,h}\", GLOB_BRACE) returned %d, gl_pathc %zu, "
	  "gl_pathv %p; expected: %d (GLOB_NOMATCH)\n",
	  ret == GLOB_NOMATCH ? "ok" : "BUG", ret, g.gl_pathc, g.gl_pathv,
	  GLOB_NOMATCH);
  return 0;
}
