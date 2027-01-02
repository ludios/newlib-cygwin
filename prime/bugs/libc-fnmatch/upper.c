/* With FNM_CASEFOLD, [[:upper:]] matches nothing at all. */
#include <fnmatch.h>
#include <stdio.h>

static void
t (const char *p, const char *s, int want)
{
  int got = fnmatch (p, s, FNM_CASEFOLD);
  printf ("%s: fnmatch (\"%s\", \"%s\", FNM_CASEFOLD) = %d, expected %d\n",
	  got == want ? "ok" : "BUG", p, s, got, want);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  t ("[[:upper:]]", "A", 0);
  t ("[[:upper:]]*", "README", 0);
  t ("[![:upper:]]*", "README", 1);
}
