/* In brackets, \[ followed by : . or = is taken as the beginning of a
   character class etc., although it is quoted. */
#include <fnmatch.h>
#include <stdio.h>

static void
t (const char *p, const char *s, int want)
{
  int got = fnmatch (p, s, 0);
  printf ("%s: fnmatch (\"%s\", \"%s\", 0) = %d, expected %d\n",
	  got == want ? "ok" : "BUG", p, s, got, want);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  t ("[\\[:alpha:]]", "[]", 0);
  t ("[\\[:alpha:]]", ":]", 0);
  t ("[\\[:alpha:]]", "z", 1);
  t ("[\\[.x.]*", ".x", 0);
}
