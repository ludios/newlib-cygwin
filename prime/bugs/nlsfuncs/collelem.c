/* next_unicode_char() finds a shorter collating element, or none. */
#include <fnmatch.h>
#include <locale.h>
#include <stdio.h>

int main ()
{
  static const char *const t[][2] = { { "[[.dz.]]a", "dza" }, { "[[.ddz.]]a", "ddza" }, { "[[.lly.]]", "lly" }, { "[[.sz.]]a", "sza" } };
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *l = setlocale (LC_ALL, "hu_HU.UTF-8");
  for (int i = 0; i < sizeof t / sizeof *t; i++)
    {
      int r = fnmatch (t[i][0], t[i][1], 0);
      printf ("%s %s: fnmatch (\"%s\", \"%s\") = %d, expected 0\n", r ? "BUG" : "ok", l ? l : "(no locale)", t[i][0], t[i][1], r);
    }
}
