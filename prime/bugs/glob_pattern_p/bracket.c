/* A '[' without a later ']', or a ']' without an earlier '[', is an ordinary
   character, for glob() and for glob_pattern_p(). */
#include <glob.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int
main (void)
{
  static const struct { const char *pattern; int expected; } tests[] = {
    { "a[1", 0 }, { "a]1", 0 }, { "a]1[", 0 }, { "a[1]", 1 }, { "[]", 1 },
  };
  int bad = 0;

  setvbuf (stdout, NULL, _IONBF, 0);
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++)
    for (int quote = 0; quote < 2; quote++)
      {
	int r = !!glob_pattern_p (tests[i].pattern, quote);
	if (r == tests[i].expected)
	  continue;
	bad++;
	/* Show that glob() itself treats the pattern as a plain name. */
	glob_t g;
	close (open (tests[i].pattern, O_CREAT | O_WRONLY, 0600));
	int err = glob (tests[i].pattern, 0, NULL, &g);
	int plain = !err && g.gl_pathc == 1
		    && !strcmp (g.gl_pathv[0], tests[i].pattern);
	unlink (tests[i].pattern);
	printf ("BUG glob_pattern_p (\"%s\", %d) returned %d, expected %d;"
		" glob() matches only the file of that name: %s\n",
		tests[i].pattern, quote, r, tests[i].expected,
		plain ? "yes" : "no");
      }
  if (!bad)
    printf ("ok: all results are right\n");
  return bad != 0;
}
