/* glob_pattern_p (PATTERN, 1) has to ignore characters after a backslash. */
#include <glob.h>
#include <stdio.h>

int
main (void)
{
  static const struct { const char *pattern; int quote, expected; } tests[] = {
    { "a\\*b", 1, 0 }, { "\\?", 1, 0 }, { "\\[a\\]", 1, 0 }, { "\\\\", 1, 0 },
    { "a\\", 1, 0 }, { "plain", 1, 0 }, { "\\\\*", 1, 1 }, { "\\*?", 1, 1 },
    { "*", 1, 1 }, { "\\*", 0, 1 }, { "\\a", 0, 0 },
  };
  int bad = 0;

  setvbuf (stdout, NULL, _IONBF, 0);
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++)
    {
      int r = !!glob_pattern_p (tests[i].pattern, tests[i].quote);
      if (r != tests[i].expected)
	{
	  bad++;
	  printf ("BUG glob_pattern_p (\"%s\", %d) returned %d, expected %d\n",
		  tests[i].pattern, tests[i].quote, r, tests[i].expected);
	}
    }
  if (!bad)
    printf ("ok: all %zu results are right\n", sizeof tests / sizeof *tests);
  return bad != 0;
}
