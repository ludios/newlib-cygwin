/* The functions with a clock must refuse clocks other than CLOCK_REALTIME and
   CLOCK_MONOTONIC. */
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t c = PTHREAD_COND_INITIALIZER;
static pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
static const clockid_t clocks[] = { CLOCK_THREAD_CPUTIME_ID, 12345, -1 };
static volatile int which, clk, done, ret;

static void *
fn (void *arg)
{
  struct timespec ts;
  clock_gettime (CLOCK_MONOTONIC, &ts);
  ts.tv_sec += 1;
  ts.tv_nsec = 0;
  clockid_t id = clocks[clk];
  errno = 0;
  if (which == 0)
    {
      pthread_mutex_lock (&m);
      ret = pthread_cond_clockwait (&c, &m, id, &ts);
      pthread_mutex_unlock (&m);
    }
  else if (which == 1)
    ret = pthread_rwlock_clockrdlock (&rw, id, &ts);
  done = 1;
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *name[] = { "pthread_cond_clockwait", "pthread_rwlock_clockrdlock" };
  pthread_rwlock_wrlock (&rw);
  for (which = 0; which < 2; which++)
    for (clk = 0; clk < 3; clk++)
      {
	pthread_t t;
	done = 0;
	pthread_create (&t, NULL, fn, NULL);
	for (int i = 0; i < 30 && !done; i++)
	  usleep (100000);
	if (!done)
	  printf ("BUG: %s() with clock %d still waits after 3 s, expected EINVAL (%d)\n", name[which], (int) clocks[clk], EINVAL);
	else
	  printf ("%s: %s() with clock %d returned %d, expected EINVAL (%d)\n", ret == EINVAL ? "ok" : "BUG", name[which], (int) clocks[clk], ret, EINVAL);
	if (!done && !which)
	  pthread_cond_broadcast (&c), usleep (100000);
	else if (!done)
	  pthread_cancel (t), pthread_join (t, NULL);
      }
  _exit (0);
}
