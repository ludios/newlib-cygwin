/* A very long time, such as the largest time_t, means "practically never".  */
#include <errno.h>
#include <pthread.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static volatile int hits;
static void on_signal (int sig) { hits++; }

static void *
watchdog (void *arg)
{
  sleep (4);
  puts ("BUG: timer_delete() hangs, expected that it returns");
  _exit (1);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGALRM, on_signal);
  timer_t t;
  timer_create (CLOCK_MONOTONIC, NULL, &t);
  struct itimerspec it = {{0, 0}, {LONG_MAX, 0}};
  int res = timer_settime (t, 0, &it, NULL);
  for (struct timespec ts = {1, 0}; nanosleep (&ts, &ts); );
  printf ("%s: timer_settime (LONG_MAX seconds) = %d, expired %d times within 1 s, expected 0\n",
	  hits || res ? "BUG" : "ok", res, hits);

  hits = 0;
  struct itimerval iv = {{0, 0}, {LONG_MAX, 0}};
  res = setitimer (ITIMER_REAL, &iv, NULL);
  for (struct timespec ts = {1, 0}; nanosleep (&ts, &ts); );
  printf ("%s: setitimer (LONG_MAX seconds) = %d, expired %d times within 1 s, expected 0\n",
	  hits || res ? "BUG" : "ok", res, hits);

  hits = 0;
  timer_create (CLOCK_REALTIME, NULL, &t);
  res = timer_settime (t, TIMER_ABSTIME, &it, NULL);
  for (struct timespec ts = {1, 0}; nanosleep (&ts, &ts); );
  printf ("%s: absolute timer_settime (LONG_MAX seconds) = %d, expired %d times within 1 s, expected 0\n",
	  hits || res ? "BUG" : "ok", res, hits);
  hits = 0;
  timer_create (CLOCK_MONOTONIC, NULL, &t);
  struct itimerspec it2 = {{LONG_MAX, 0}, {0, 100000000}};
  errno = 0;
  res = timer_settime (t, 0, &it2, NULL);
  for (struct timespec ts = {1, 0}; nanosleep (&ts, &ts); );
  printf ("%s: interval of LONG_MAX seconds: %d, %s, expired %d times within 1 s, expected 0 and 1\n",
	  hits != 1 || res ? "BUG" : "ok", res, strerror (errno), hits);
  pthread_t wd;
  pthread_create (&wd, NULL, watchdog, NULL);
  timer_delete (t);
  puts ("ok: timer_delete() returned");
  _exit (0);
}
