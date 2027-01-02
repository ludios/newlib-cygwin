/* SIGEV_THREAD without attributes: does each expiration leak memory?  */
#include <malloc.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static volatile int hits;
static void notify (union sigval v) { __sync_fetch_and_add (&hits, 1); }

static size_t in_use (void)
{
#ifdef __CYGWIN__
  return mallinfo ().uordblks;
#else
  return mallinfo2 ().uordblks;
#endif
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  timer_t t;
  struct sigevent ev = {.sigev_notify = SIGEV_THREAD};
  ev.sigev_notify_function = notify;
  timer_create (CLOCK_MONOTONIC, &ev, &t);
  struct itimerspec it = {{0, 1000000}, {0, 1000000}}, off = {0};
  timer_settime (t, 0, &it, NULL);
  sleep (1);
  timer_settime (t, 0, &off, NULL);
  usleep (200000);
  int h0 = hits;
  size_t m0 = in_use ();
  timer_settime (t, 0, &it, NULL);
  sleep (8);
  timer_settime (t, 0, &off, NULL);
  usleep (200000);
  int h = hits - h0;
  long m = in_use () - m0;
  printf ("%s: %d expirations, %ld more bytes of malloc() in use, i.e. %.1f per expiration, expected 0\n",
	  m > h * 10L ? "BUG" : "ok", h, m, (double) m / h);
  return 0;
}
