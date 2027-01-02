/* With FNM_PATHNAME, a [ without a ] before the next slash isn't taken
   literally. */
#include <fnmatch.h>
#include <stdio.h>

static void
t (const char *p, const char *s, int flags, int want)
{
  int got = fnmatch (p, s, flags);
  printf ("%s: fnmatch (\"%s\", \"%s\", %s) = %d, expected %d\n",
	  got == want ? "ok" : "BUG", p, s, flags ? "FNM_PATHNAME" : "0", got, want);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  t ("a[1", "a[1", FNM_PATHNAME, 0);
  t ("a[1/b", "a[1/b", 0, 0);
  t ("a[1/b", "a[1/b", FNM_PATHNAME, 0);
  t ("a[1/*.c", "a[1/b.c", FNM_PATHNAME, 0);
}
