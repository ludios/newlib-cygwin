/* Absolute times that are very far away: the end of time must not come at once,
   and a time before 1970 has passed, but is valid. */
#include <stdio.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

static void *
fn (void *arg)
{
  return (void *) (long) pthread_mutex_timedlock (&m, arg);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct timespec far = { LONG_MAX, 0 }, before = { -1, 0 };
  pthread_t t;
  void *r;

  pthread_mutex_lock (&m);
  pthread_create (&t, NULL, fn, &far);
  usleep (500000);
  pthread_mutex_unlock (&m);	/* now the other thread gets it */
  pthread_join (t, &r);
  printf ("%s: pthread_mutex_timedlock() with tv_sec = LONG_MAX returned %ld (%s), expected 0\n",
	  r ? "BUG" : "ok", (long) r, strerror ((long) r));
  pthread_mutex_trylock (&m);
  pthread_create (&t, NULL, fn, &before);
  pthread_join (t, &r);
  printf ("%s: pthread_mutex_timedlock() with tv_sec = -1 returned %ld (%s), expected %d (%s)\n",
	  (long) r == ETIMEDOUT ? "ok" : "BUG", (long) r, strerror ((long) r), ETIMEDOUT, strerror (ETIMEDOUT));
  return 0;
}
