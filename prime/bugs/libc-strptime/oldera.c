/* Years before the first era, which are counted backwards */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <locale.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "zh_TW.UTF-8");
  for (int y = 1911; y >= 1905; y -= 3)
    {
      struct tm a = { .tm_year = y - 1900, .tm_mon = 2, .tm_mday = 15 }, b = { 0 };
      char s[100];
      strftime (s, sizeof s, "%EY", &a);
      char *end = strptime (s, "%EY", &b);
      printf ("%s: strptime (\"%s\", \"%%EY\") returned %s, tm_year = %d, expected a pointer and %d\n", end && b.tm_year == a.tm_year ? "ok" : "BUG", s, end ? "a pointer" : "NULL", b.tm_year, a.tm_year);
    }
}
