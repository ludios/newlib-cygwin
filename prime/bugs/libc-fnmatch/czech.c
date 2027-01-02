/* In Czech, Hungarian, Danish etc., brackets take two letters such as "ch"
   as one character, which neither [c] nor [a-z] matches.  Linux: build the
   locales with localedef, and set LOCPATH. */
#include <fnmatch.h>
#include <locale.h>
#include <stdio.h>

static void
t (const char *locale, const char *p, const char *s, int want)
{
  const char *l = setlocale (LC_ALL, locale);
  int got = fnmatch (p, s, 0);
  printf ("%s: %s: fnmatch (\"%s\", \"%s\", 0) = %d, expected %d\n",
	  got == want ? "ok" : "BUG", l ?: "no locale", p, s, got, want);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  t ("en_US.UTF-8", "[Cc]hangelog", "Changelog", 0);
  t ("cs_CZ.UTF-8", "[Cc]hangelog", "Changelog", 0);
  t ("cs_CZ.UTF-8", "[[:alpha:]][[:alpha:]]", "ch", 0);
  t ("cs_CZ.UTF-8", "[[:alpha:]]", "ch", 1);
  t ("cs_CZ.UTF-8", "[!x]heck.c", "check.c", 0);
  t ("cs_CZ.UTF-8", "[a-z]heck.c", "check.c", 0);
  t ("cs_CZ.UTF-8", "[[.ch.]]eck.c", "check.c", 0);
  t ("hu_HU.UTF-8", "[a-z]zoveg", "szoveg", 0);
  t ("da_DK.UTF-8", "[Aa]arhus", "Aarhus", 0);
}
