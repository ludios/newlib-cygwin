/* A mutex that the thread has locked must be locked in the child of fork(). */
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static void *fn (void *arg) { return (void *) (long) pthread_mutex_trylock (&m); }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_mutex_lock (&m);
  if (!fork ())
    {
      pthread_t t;
      void *r;
      pthread_create (&t, NULL, fn, NULL);
      pthread_join (t, &r);
      printf ("%s: main has the mutex since before fork(); in the child, pthread_mutex_trylock() in another thread returned %ld, expected EBUSY (%d)\n",
	      (long) r == EBUSY ? "ok" : "BUG", (long) r, EBUSY);
      _exit (0);
    }
  wait (NULL);
  return 0;
}
