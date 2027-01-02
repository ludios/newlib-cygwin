/* starttime and utime (fields 22 and 14) in /proc/PID/stat must survive exec. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static void
get (long *start, long *utime)
{
  char buf[2000];
  FILE *f = fopen ("/proc/self/stat", "r");
  fgets (buf, sizeof buf, f);
  fclose (f);
  sscanf (strrchr (buf, ')') + 1, " %*c %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %ld %*s %*s %*s %*s %*s %*s %*s %ld", utime, start);
}

int
main (int argc, char **argv)
{
  long start, utime;
  char a[30], b[30];
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      for (volatile long i = 0; i < 500000000; i++);
      sleep (1);
      get (&start, &utime);
      sprintf (a, "%ld", start);
      sprintf (b, "%ld", utime);
      execl (argv[0], argv[0], a, b, NULL);
      return 1;
    }
  get (&start, &utime);
  double hz = sysconf (_SC_CLK_TCK);
  printf ("%s: start time of PID %d before exec: %.2f s after boot, after: %.2f, expected no change; utime: %.2f s before, %.2f s after\n",
	  start == atol (argv[1]) ? "ok" : "BUG", getpid (), atol (argv[1]) / hz, start / hz, atol (argv[2]) / hz, utime / hz);
}
