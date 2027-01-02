/* strcoll() returns 0 for different strings, so "sort -u" drops lines. */
#include <locale.h>
#include <stdio.h>
#include <string.h>

int main ()
{
  static const char *const pairs[][2] = {
    { "Strasse", "Stra\u00dfe" }, { "aether", "\u00e6ther" }, { "fi", "\ufb01" }, { "coop", "co\u00adop" },
  };
  int bad = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "de_DE.UTF-8");
  for (int i = 0; i < 4; i++)
    {
      int r = strcoll (pairs[i][0], pairs[i][1]);
      printf ("strcoll (\"%s\", \"%s\") = %d\n", pairs[i][0], pairs[i][1], r);
      bad += !r;
    }
  printf ("%s %d of 4 pairs of different strings compare equal, expected 0\n", bad ? "BUG" : "ok", bad);
}
