/* In the C locale, each character is only equivalent to itself. */
#include <fnmatch.h>
#include <locale.h>
#include <stdio.h>

int
main (void)
{
  static const char *const t[][2] = { { "C", "A" }, { "POSIX", "A" }, { "C.UTF-8", "A" }, { "C.UTF-8", "\xc3\xa4" } };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < sizeof t / sizeof *t; i++)
    {
      setlocale (LC_ALL, t[i][0]);
      int r = fnmatch ("[[=a=]]", t[i][1], 0);
     
      printf ("%s: %s: fnmatch (\"[[=a=]]\", \"%s\", 0) = %d, expected 1\n",
	      r ? "ok" : "BUG", t[i][0], t[i][1], r);
    }
}
