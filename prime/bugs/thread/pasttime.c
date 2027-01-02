/* pthread_cond_timedwait() with a time that has passed must "nonetheless release
   and re-acquire the mutex" (POSIX), so that other threads can go on. */
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t c = PTHREAD_COND_INITIALIZER;
static volatile int ready;

static void *
fn (void *arg)
{
  pthread_mutex_lock (&m);
  ready = 1;
  pthread_mutex_unlock (&m);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  struct timespec past = { 1, 0 };
  time_t end = time (NULL) + 5;
  pthread_mutex_lock (&m);
  pthread_create (&t, NULL, fn, NULL);
  long n = 0;
  while (!ready && time (NULL) < end)
    {
      pthread_cond_timedwait (&c, &m, &past);
      n++;
    }
  printf ("%s: another thread %s the mutex during %ld calls of pthread_cond_timedwait()\n",
	  ready ? "ok" : "BUG", ready ? "got" : "didn't get", n);
  _exit (0);
}
