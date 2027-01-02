/* If mtx_timedlock() gives up in the moment in which the owner unlocks the
   mutex, its event stays signalled, and then two threads get the mutex. */
#include <stdio.h>
#include <stdlib.h>
#include <threads.h>
#include <time.h>
#include <stdatomic.h>

static mtx_t m;
static atomic_int inside, stop, violations, timeouts, locks;

static long long
now (clockid_t c)
{
  struct timespec ts;
  clock_gettime (c, &ts);
  return ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static void
spin (long long ns)
{
  long long end = now (CLOCK_MONOTONIC) + ns;
  while (now (CLOCK_MONOTONIC) < end)
    ;
}

static int
worker (void *arg)
{
  unsigned seed = (unsigned) (size_t) arg;
  while (!stop)
    {
      long long t = now (CLOCK_REALTIME) + rand_r (&seed) % 3000000;
      struct timespec ts = { t / 1000000000, t % 1000000000 };
      int r = mtx_timedlock (&m, &ts);
      if (r == thrd_timedout)
	{
	  timeouts++;
	  continue;
	}
      if (r != thrd_success)
	{
	  printf ("mtx_timedlock: %d\n", r);
	  exit (1);
	}
      locks++;
      if (atomic_fetch_add (&inside, 1) != 0)
	violations++;
      spin (rand_r (&seed) % 3000000);
      if (atomic_fetch_sub (&inside, 1) != 1)
	violations++;
      mtx_unlock (&m);
      spin (rand_r (&seed) % 300000);
    }
  return 0;
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int secs = argc > 1 ? atoi (argv[1]) : 15;
  mtx_init (&m, mtx_timed);
  thrd_t t[3];
  for (int i = 0; i < 3; i++)
    thrd_create (&t[i], worker, (void *) (size_t) (i + 1));
  long long start = now (CLOCK_MONOTONIC);
  while (now (CLOCK_MONOTONIC) - start < secs * 1000000000LL && violations < 5)
    thrd_sleep (&(struct timespec) { 0, 50000000 }, NULL);
  double took = (now (CLOCK_MONOTONIC) - start) / 1e9;
  stop = 1;
  for (int i = 0; i < 3; i++)
    thrd_join (t[i], NULL);
  printf ("%s: %d times, a thread got the mutex while another one had it, expected 0 (%d locks, %d timeouts, %.1f s)\n",
	  violations ? "BUG" : "ok", violations, locks, timeouts, took);
}
