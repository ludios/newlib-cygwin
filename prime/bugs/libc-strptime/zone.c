/* %Z with a time zone that isn't the local one */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setenv ("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
  static const char *t[] = { "2024-06-05 12:00 UTC", "2024-06-05 12:00 CEST", "2024-06-05 12:00 EDT", "2024-06-05 12:00 GMT" };
  for (int i = 0; i < 4; i++)
    {
      struct tm tm = { 0 };
      char *end = strptime (t[i], "%Y-%m-%d %H:%M %Z", &tm);
      printf ("%s: strptime (\"%s\", \"%%Y-%%m-%%d %%H:%%M %%Z\") returned %s, expected a pointer to the end\n", end && !*end ? "ok" : "BUG", t[i], end ? "a pointer" : "NULL");
    }
}
