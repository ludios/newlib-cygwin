/* Very long times must not overflow. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <limits.h>

static void handler (int sig) { }

static void check (const char *name, int r, int e, double t, int ok)
{
  printf ("%s: %s returned %d, errno %d (%s) after %.1f s, expected EINTR after 1 s\n", ok ? "ok" : "BUG", name, r, e, r ? (e == EINTR ? "EINTR" : e == EAGAIN ? "EAGAIN" : "?") : "-", t);
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGALRM, handler);
  long secs[] = { LONG_MAX, LONG_MAX / 1000000000, 2000000000000 };
  for (int i = 0; i < 3; i++)
    {
      struct timespec a, b, ts = { secs[i], 999999999 }, rem = { -1, -1 };
      char name[200];
      for (int k = 0; k < 3; k++)
	{
	  alarm (1);
	  clock_gettime (CLOCK_MONOTONIC, &a);
	  errno = 0;
	  sigset_t set;
	  sigemptyset (&set);
	  sigaddset (&set, SIGUSR1);
	  int r, e;
	  if (k == 0)
	    { r = nanosleep (&ts, &rem); e = errno; }
	  else if (k == 1)
	    { e = clock_nanosleep (CLOCK_REALTIME, TIMER_ABSTIME, &ts, NULL); r = e ? -1 : 0; }
	  else
	    { r = sigtimedwait (&set, NULL, &ts); e = errno; }
	  clock_gettime (CLOCK_MONOTONIC, &b);
	  double t = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
	  sprintf (name, "%s (%ld s)", k == 0 ? "nanosleep" : k == 1 ? "clock_nanosleep TIMER_ABSTIME" : "sigtimedwait", secs[i]);
	  check (name, r, e, t, r == -1 && e == EINTR && t > 0.5);
	  alarm (0);
	}
    }
  return 0;
}
