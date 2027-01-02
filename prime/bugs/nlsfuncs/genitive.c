/* %B after a day has the nominative of the month. */
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

int main ()
{
  static const char *const l[][2] = { { "ru_RU.UTF-8", "1 января" }, { "pl_PL.UTF-8", "1 stycznia" } };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 2; i++)
    {
      struct tm tm = { .tm_mday = 1, .tm_year = 127 };
      char b[100];
      setlocale (LC_ALL, l[i][0]);
      strftime (b, sizeof b, "%e %B", &tm);
      printf ("%s strftime (\"%%e %%B\") in %s: \"%s\", expected \" %s\"\n", strcmp (b + 1, l[i][1]) ? "BUG" : "ok", l[i][0], b, l[i][1]);
    }
}
