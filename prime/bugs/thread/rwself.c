/* pthread_rwlock_rdlock() by the thread that has the write lock */
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
#include <unistd.h>

static pthread_rwlock_t lock = PTHREAD_RWLOCK_INITIALIZER;
static volatile int ret = -1;

static void *
fn (void *arg)
{
  pthread_rwlock_wrlock (&lock);
  ret = pthread_rwlock_rdlock (&lock);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  for (int i = 0; i < 30 && ret == -1; i++)
    usleep (100000);
  if (ret == -1)
    printf ("BUG: pthread_rwlock_rdlock() hangs, expected EDEADLK (%d)\n", EDEADLK);
  else
    printf ("%s: pthread_rwlock_rdlock() returned %d, expected EDEADLK (%d)\n", ret == EDEADLK ? "ok" : "BUG", ret, EDEADLK);
  _exit (0);
}
