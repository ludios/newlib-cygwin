/* While no DNS server answers, signals must still interrupt or end a program that waits in res_query(). */
#include "fake.h"
#include <time.h>
static uc *answer (struct query *q, uc *p) { return NULL; }
static double t0;
static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void handler (int s) { double t = now () - t0; printf ("%s: alarm (1) called the handler after %.1f s; expected: 1.0\n", t > 4 ? "BUG" : "ok", t); _exit (0); }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  for (int sig = 0; sig <= 9; sig += 9)	/* 0, SIGKILL */
    {
      pid_t pid = fork (); t0 = now ();
      if (!pid)
	{
	  uc a[512]; hook ();
	  if (!sig) { signal (SIGALRM, handler); alarm (1); }
	  res_query ("www.test", 1, 1, a, sizeof a); _exit (0);
	}
      if (sig) { sleep (1); kill (pid, sig); }
      waitpid (pid, NULL, 0); double t = now () - t0;
      if (sig) printf ("%s: kill -%d after 1 s ended the process after %.1f s; expected: 1.0\n", t > 4 ? "BUG" : "ok", sig, t);
    }
  stop_server ();
}
