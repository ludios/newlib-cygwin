/* Spaces before numbers, as strftime() writes them */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <locale.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct tm a = { .tm_year = 124, .tm_mon = 0, .tm_mday = 5, .tm_hour = 9, .tm_min = 7, .tm_wday = 5, .tm_yday = 4 };
  static const char *t[][2] = { { "C", "%e %H:%M" }, { "C", "%k:%M" }, { "C", "%l:%M %p" }, { "C", "%Y%m%e" }, { "en_US.UTF-8", "%x" }, { "en_US.UTF-8", "%X" } };
  for (int i = 0; i < 6; i++)
    {
      struct tm b = { 0 };
      char s[100];
      setlocale (LC_ALL, t[i][0]);
      strftime (s, sizeof s, t[i][1], &a);
      char *end = strptime (s, t[i][1], &b);
      printf ("%s: %s: strptime (\"%s\", \"%s\") returned %s, expected a pointer to the end\n", end && !*end ? "ok" : "BUG", t[i][0], s, t[i][1], !end ? "NULL" : *end ? "a wrong pointer" : "a pointer to the end");
    }
}
