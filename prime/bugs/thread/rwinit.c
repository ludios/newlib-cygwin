/* Two threads use a rwlock with PTHREAD_RWLOCK_INITIALIZER for the first time at
   the same moment.  Only one may get the write lock. */
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

#define N 5000
static pthread_rwlock_t locks[N];
static pthread_barrier_t start;
static volatile int turn[2], inside[N], both, failed;

static void *
fn (void *arg)
{
  int me = (long) arg;
  for (int i = 0; i < N; i++)
    {
      turn[me] = i + 1;
      while (turn[!me] < i + 1)
	__builtin_ia32_pause ();
      pthread_rwlock_wrlock (&locks[i]);
      if (__sync_add_and_fetch (&inside[i], 1) == 2)
	__sync_fetch_and_add (&both, 1);
      for (volatile int j = 0; j < 50000; j++)
	;
      __sync_sub_and_fetch (&inside[i], 1);
      if (pthread_rwlock_unlock (&locks[i]))
	__sync_fetch_and_add (&failed, 1);
    }
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t[2];
  for (int i = 0; i < N; i++)
    locks[i] = (pthread_rwlock_t) PTHREAD_RWLOCK_INITIALIZER;
  for (long i = 0; i < 2; i++)
    pthread_create (&t[i], NULL, fn, (void *) i);
  for (int i = 0; i < 2; i++)
    pthread_join (t[i], NULL);
  printf ("%s: with %d of %d new rwlocks, both threads had the write lock, and %d calls of pthread_rwlock_unlock() failed, expected 0 and 0\n",
	  both || failed ? "BUG" : "ok", both, N, failed);
  return 0;
}
