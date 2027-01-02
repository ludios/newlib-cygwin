/* The program destroys its pthread_attr_t after timer_create(). The expired
   timer must still start its function, and timer_delete() must return.  */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static volatile int hits;
static void notify (union sigval v) { __sync_fetch_and_add (&hits, 1); }

static void *
watchdog (void *arg)
{
  sleep (8);
  puts ("BUG: timer_delete() hangs, expected that it returns");
  _exit (1);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_attr_t attr;
  pthread_attr_init (&attr);
  pthread_attr_setdetachstate (&attr, PTHREAD_CREATE_DETACHED);
  timer_t t;
  struct sigevent ev = {.sigev_notify = SIGEV_THREAD};
  ev.sigev_notify_function = notify;
  ev.sigev_notify_attributes = &attr;
  int res = timer_create (CLOCK_MONOTONIC, &ev, &t);
  pthread_attr_destroy (&attr);

  struct itimerspec it = {{0, 50000000}, {0, 50000000}};
  res |= timer_settime (t, 0, &it, NULL);
  sleep (1);
  printf ("%s: %d expirations of the 50 ms timer in 1 s, expected about 20 (res %d)\n",
	  hits > 2 ? "ok" : "BUG", hits, res);
  pthread_t wd;
  pthread_create (&wd, NULL, watchdog, NULL);
  timer_delete (t);
  puts ("ok: timer_delete() returned");
  _exit (0);
}
