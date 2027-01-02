/* A pthread_mutex_timedlock() that times out at the moment when the owner
   unlocks the mutex must not break it. */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static struct timespec deadline;
static volatile int step, got;

static long
ns (void)
{
  struct timespec ts;
  clock_gettime (CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000000000 + ts.tv_nsec;
}

static void spin (long t) { for (long end = ns () + t; ns () < end; ) ; }
static void await (int n) { while (step != n) __builtin_ia32_pause (); }

static void *
fn (void *arg)
{
  for (int i = 0;; i += 4)
    {
      await (i + 1);
      int r = pthread_mutex_timedlock (&m, &deadline);
      if (!r)
	pthread_mutex_unlock (&m);
      *(int *) arg += r != 0;
      step = i + 2;
      await (i + 3);
      pthread_mutex_lock (&m);	/* while main has it */
      got = 1;
      pthread_mutex_unlock (&m);
      step = i + 4;
    }
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  int both = 0, timeouts = 0, rounds = 0;
  pthread_create (&t, NULL, fn, &timeouts);
  for (long end = ns () + 20000000000; ns () < end && !both; rounds++)
    {
      pthread_mutex_lock (&m);
      clock_gettime (CLOCK_REALTIME, &deadline);
      if ((deadline.tv_nsec += 2000000) >= 1000000000)
	deadline.tv_sec++, deadline.tv_nsec -= 1000000000;
      step++;
      /* Wake up when the other thread's time is over. */
      clock_nanosleep (CLOCK_REALTIME, TIMER_ABSTIME, &deadline, NULL);
      spin (random () % 15000);
      pthread_mutex_unlock (&m);
      await (rounds * 4 + 2);

      /* Now everything is unlocked. */
      pthread_mutex_lock (&m);
      got = 0;
      step++;
      spin (100000);
      both += got;
      pthread_mutex_unlock (&m);
      await (rounds * 4 + 4);
    }
  printf ("%s: after %d rounds and %d timeouts, two threads had the mutex at the same time %d times, expected 0\n",
	  both ? "BUG" : "ok", rounds, timeouts, both);
  _exit (0);
}
