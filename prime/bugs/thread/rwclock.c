/* A wait with CLOCK_MONOTONIC must last until the given time, also if the
   thread was woken before, but another one was faster. */
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>

static pthread_rwlock_t lock = PTHREAD_RWLOCK_INITIALIZER;
static volatile int ret = -1;
static double waited;

static double
now (void)
{
  struct timespec ts;
  clock_gettime (CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void *
reader (void *arg)
{
  struct timespec ts;
  clock_gettime (CLOCK_MONOTONIC, &ts);
  ts.tv_sec += 10;
  double start = now ();
  ret = pthread_rwlock_clockrdlock (&lock, CLOCK_MONOTONIC, &ts);
  waited = now () - start;
  if (!ret)
    pthread_rwlock_unlock (&lock);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_rwlock_wrlock (&lock);
  pthread_t t;
  pthread_create (&t, NULL, reader, NULL);
  usleep (500000);
  /* Take the lock again before the reader gets it. */
  for (int i = 0; i < 100 && ret == -1; i++)
    {
      pthread_rwlock_unlock (&lock);
      pthread_rwlock_wrlock (&lock);
      usleep (20000);
    }
  pthread_rwlock_unlock (&lock);
  pthread_join (t, NULL);
  printf ("%s: pthread_rwlock_clockrdlock() with a timeout of 10 s returned %d (%s) after %.1f s, expected 0 or a wait of 10 s\n",
	  ret == 0 || waited > 9.9 ? "ok" : "BUG", ret, strerror (ret), waited);
  return 0;
}
