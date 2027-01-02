/* tm_yday and tm_wday if the month is a name */
#include <stdio.h>
#include <string.h>
#include <time.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *t[][2] = { { "15 Mar 2024", "%d %b %Y" }, { "March 15, 2024", "%B %d, %Y" }, { "15 03 2024", "%d %m %Y" }, { "Fri Mar 15 12:00:00 2024", "%c" } };
  for (int i = 0; i < 4; i++)
    {
      struct tm tm;
      memset (&tm, 0, sizeof tm);
      char *end = strptime (t[i][0], t[i][1], &tm);
      printf ("%s: strptime (\"%s\", \"%s\") = %s sets tm_yday = %d, tm_wday = %d, expected 74 and 5\n", tm.tm_yday == 74 && tm.tm_wday == 5 ? "ok" : "BUG", t[i][0], t[i][1], end ? "success" : "NULL", tm.tm_yday, tm.tm_wday);
    }
}
