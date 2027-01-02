/* kill() of a child that is just exiting */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <sys/wait.h>
static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int errs[200] = { 0 }, bad = 0, runs = 50, e, early = 0;
  double longest = 0;
  for (int i = 0; i < runs; i++)
    {
      pid_t p = fork ();
      if (!p) { usleep (30000); _exit (0); }
      double t0 = now (), first = 0;
      int st;
      /* until it is reaped below, the child exists, so kill() must succeed */
      for (;;)
	{
	  if (kill (p, SIGCONT) && !first) { bad++; errs[errno]++; first = now (); if (first - t0 < .02) early++; }
	  if (waitpid (p, &st, WNOHANG) == p) break;
	}
      if (first && now () - first > longest) longest = now () - first;
    }
  printf ("%s: with %d of %d children that were just exiting, kill() failed before waitpid() returned them (expected 0)", bad ? "BUG" : "ok", bad, runs);
  for (e = 0; e < 200; e++) if (errs[e]) printf ("; %d x %s", errs[e], strerror (e));
  printf ("; for up to %.1f ms; %d within the first 20 ms\n", longest * 1000, early);
  return 0;
}
