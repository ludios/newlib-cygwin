/* tm_wday for dates before 1970 */
#include <stdio.h>
#include <string.h>
#include <time.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const struct { const char *s; int wday; } t[] = { { "1969-07-20", 0 }, { "1960-01-01", 5 }, { "1945-05-08", 2 }, { "1900-01-01", 1 }, { "1970-01-01", 4 }, { "2024-02-29", 4 } };
  for (int i = 0; i < 6; i++)
    {
      struct tm tm;
      memset (&tm, 0, sizeof tm);
      strptime (t[i].s, "%Y-%m-%d", &tm);
      printf ("%s: strptime (\"%s\", \"%%Y-%%m-%%d\") sets tm_wday to %d, expected %d\n", tm.tm_wday == t[i].wday ? "ok" : "BUG", t[i].s, tm.tm_wday, t[i].wday);
    }
}
