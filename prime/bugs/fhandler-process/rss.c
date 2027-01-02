/* Field 24 of /proc/PID/stat is the resident set size in pages, like field 2 of
   statm. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int
main ()
{
  char buf[2000];
  long rss, statm, status = 0, kb = getpagesize () / 1024;
  setvbuf (stdout, NULL, _IONBF, 0);
  FILE *f = fopen ("/proc/self/stat", "r");
  fgets (buf, sizeof buf, f);
  sscanf (strrchr (buf, ')') + 1, " %*c %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %ld", &rss);
  f = fopen ("/proc/self/statm", "r");
  fscanf (f, "%*s %ld", &statm);
  f = fopen ("/proc/self/status", "r");
  while (fgets (buf, sizeof buf, f))
    sscanf (buf, "VmRSS: %ld", &status);
  printf ("%s: RSS in /proc/self/stat: %ld pages = %ld kB, expected about %ld pages = %ld kB, as in statm; status: %ld kB\n",
	  rss > 3 * statm ? "BUG" : "ok", rss, rss * kb, statm, statm * kb, status);
}
