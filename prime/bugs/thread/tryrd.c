/* A reader that takes its lock again with pthread_rwlock_tryrdlock() while a
   writer waits: pthread_rwlock_rdlock() wouldn't block, so it must succeed. */
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

static pthread_rwlock_t lock = PTHREAD_RWLOCK_INITIALIZER;
static void *fn (void *arg) { pthread_rwlock_wrlock (&lock); return NULL; }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  pthread_rwlock_rdlock (&lock);
  pthread_create (&t, NULL, fn, NULL);
  usleep (300000);
  int a = pthread_rwlock_tryrdlock (&lock);
  int b = pthread_rwlock_rdlock (&lock);
  printf ("%s: for a thread that has a read lock while a writer waits, pthread_rwlock_tryrdlock() returned %d, pthread_rwlock_rdlock() %d, expected 0 and 0\n",
	  a || b ? "BUG" : "ok", a, b);
  _exit (0);
}
