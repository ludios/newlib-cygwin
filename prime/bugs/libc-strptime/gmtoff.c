/* tm_gmtoff after %Z with the name of daylight saving time */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setenv ("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
  struct tm tm = { 0 }, l;
  char z[50];
  char *end = strptime ("2024-06-05 12:00 EDT", "%Y-%m-%d %H:%M %Z", &tm);
  strftime (z, sizeof z, "%H:%M %Z %z", &tm);
  long off = tm.tm_gmtoff;
  time_t t = mktime (&tm);
  localtime_r (&t, &l);
  printf ("%s: strptime (\"... EDT\", \"... %%Z\") sets tm_isdst = %d, tm_gmtoff = %ld, and strftime () writes \"%s\", expected tm_gmtoff = %ld, \"12:00 EDT -0400\"\n", off == l.tm_gmtoff ? "ok" : "BUG", tm.tm_isdst, off, z, l.tm_gmtoff);
}
