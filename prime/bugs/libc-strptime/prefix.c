/* Names that begin with another name */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <locale.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const struct { const char *loc, *fmt; int mon, wday; } t[] = { { "cs_CZ.UTF-8", "%Y %B", 6, 0 }, { "vi_VN.UTF-8", "%Y %b", 11, 0 }, { "vi_VN.UTF-8", "%d %b %Y", 11, 0 }, { "tr_TR.UTF-8", "%A", 0, 1 }, { "tr_TR.UTF-8", "%A", 0, 6 } };
  for (int i = 0; i < 5; i++)
    {
      struct tm a = { .tm_year = 124, .tm_mon = t[i].mon, .tm_mday = 5, .tm_wday = t[i].wday }, b = { 0 };
      char s[100];
      if (!setlocale (LC_ALL, t[i].loc)) { printf ("no locale %s\n", t[i].loc); continue; }
      strftime (s, sizeof s, t[i].fmt, &a);
      char *end = strptime (s, t[i].fmt, &b);
      int ok = end && !*end && (t[i].mon ? b.tm_mon == a.tm_mon : b.tm_wday == a.tm_wday);
      printf ("%s: %s: strptime (\"%s\", \"%s\") leaves %s%s%s, tm_mon = %d, tm_wday = %d, expected \"\", %s = %d\n", ok ? "ok" : "BUG", t[i].loc, s, t[i].fmt, end ? "\"" : "", end ? end : "NULL", end ? "\"" : "", b.tm_mon, b.tm_wday, t[i].mon ? "tm_mon" : "tm_wday", t[i].mon ? t[i].mon : t[i].wday);
    }
}
