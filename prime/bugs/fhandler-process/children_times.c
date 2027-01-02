/* utime and cutime (fields 14 and 16) in /proc/PID/stat: own CPU time, and that
   of children that were waited for. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/times.h>
#include <sys/wait.h>

static void
show (const char *what, clock_t user, clock_t children)
{
  char buf[2000];
  long u, cu;
  double hz = sysconf (_SC_CLK_TCK);
  FILE *f = fopen ("/proc/self/stat", "r");
  fgets (buf, sizeof buf, f);
  fclose (f);
  sscanf (strrchr (buf, ')') + 1, " %*c %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %ld %*s %ld", &u, &cu);
  double d = cu / hz - children / hz;
  printf ("%s: %s: /proc/self/stat: utime %.1f s, cutime %.1f s; expected as from times(): %.1f s, %.1f s\n",
	  d > .2 || d < -.2 ? "BUG" : "ok", what, u / hz, cu / hz, user / hz, children / hz);
}

static void
burn (void)
{
  struct tms t, s;
  times (&s);
  do
    times (&t);
  while (t.tms_utime + t.tms_stime - s.tms_utime - s.tms_stime < sysconf (_SC_CLK_TCK));
}

int
main ()
{
  struct tms t;
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      burn ();
      _exit (0);
    }
  waitpid (pid, NULL, 0);
  times (&t);
  show ("after a child's work", t.tms_utime, t.tms_cutime);
  if (!fork ())
    {
      burn ();
      times (&t);
      show ("in a process without children", t.tms_utime, t.tms_cutime);
      _exit (0);
    }
  wait (NULL);
}
