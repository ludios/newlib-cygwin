/* A writer that gives up must let the readers in that waited behind it. */
#include <stdio.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>

static pthread_rwlock_t lock = PTHREAD_RWLOCK_INITIALIZER;
static volatile int got;

static void *
writer (void *arg)
{
  struct timespec ts;
  clock_gettime (CLOCK_REALTIME, &ts);
  ts.tv_sec += 1;
  return (void *) (long) pthread_rwlock_timedwrlock (&lock, &ts);
}

static void *
reader (void *arg)
{
  pthread_rwlock_rdlock (&lock);
  got = 1;
  pthread_rwlock_unlock (&lock);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t w, r;
  void *ret;
  pthread_rwlock_rdlock (&lock);
  pthread_create (&w, NULL, writer, NULL);
  usleep (300000);
  pthread_create (&r, NULL, reader, NULL);
  pthread_join (w, &ret);
  printf ("pthread_rwlock_timedwrlock() returned %ld\n", (long) ret);
  for (int i = 0; i < 50 && !got; i++)
    usleep (100000);
  printf ("%s: 5 s after the writer gave up, the second reader %s the lock, expected it to have it\n",
	  got ? "ok" : "BUG", got ? "has got" : "still waits for");
  _exit (0);
}
