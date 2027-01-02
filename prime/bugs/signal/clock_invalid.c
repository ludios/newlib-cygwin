/* clock_nanosleep() with a clock that doesn't exist. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>

static void handler (int sig) { }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGALRM, handler);
  int ids[] = { 10, 12, 15 };
  for (int i = 0; i < 3; i++)
    for (int flags = 0; flags <= TIMER_ABSTIME; flags += TIMER_ABSTIME)
      {
	struct timespec ts = { 1, 0 };
	alarm (5);
	int e = clock_gettime (ids[i], &ts) ? errno : 0;
	ts.tv_sec = 1;
	ts.tv_nsec = 0;
	int r = clock_nanosleep (ids[i], flags, &ts, NULL);
	int left = alarm (0);
	printf ("%s: clock_nanosleep (%d, %d, 1 s) returned %d%s, clock_gettime: %d, expected EINVAL (%d)\n",
		r == EINVAL ? "ok" : "BUG", ids[i], flags, r, r == EINTR ? " after SIGALRM" : "", e, EINVAL);
      }
  return 0;
}
