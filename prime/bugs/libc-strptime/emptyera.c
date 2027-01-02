/* %Ec, %Ex and %EX in a locale without eras */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <locale.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct tm a = { .tm_year = 124, .tm_mon = 2, .tm_mday = 15, .tm_hour = 9, .tm_min = 7, .tm_wday = 5, .tm_yday = 74 };
  static const char *f[] = { "%Ec", "%Ex", "%EX" };
  for (int i = 0; i < 3; i++)
    {
      struct tm b = { 0 };
      char s[100];
      strftime (s, sizeof s, f[i], &a);
      char *end = strptime (s, f[i], &b);
      int ok = end && !*end && (i == 2 || b.tm_mday == 15) && (i == 1 || b.tm_hour == 9);
      printf ("%s: strptime (\"%s\", \"%s\") returned %s, tm_mday = %d, tm_hour = %d, expected a pointer to the end, and the date or time\n", ok ? "ok" : "BUG", s, f[i], !end ? "NULL" : end == s ? "a pointer to the beginning" : "a pointer to the end", b.tm_mday, b.tm_hour);
    }
}
