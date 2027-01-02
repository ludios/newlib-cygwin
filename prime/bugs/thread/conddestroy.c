/* The example in POSIX's page of pthread_cond_destroy(): once all threads were
   woken, the condition variable may be destroyed. */
#include <stdio.h>
#include <errno.h>
#include <pthread.h>

#define ROUNDS 200
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond;
static int waiting, go;

static void *
fn (void *arg)
{
  pthread_mutex_lock (&m);
  waiting++;
  while (!go)
    pthread_cond_wait (&cond, &m);
  pthread_mutex_unlock (&m);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int busy = 0;
  for (int i = 0; i < ROUNDS; i++)
    {
      pthread_t t[3];
      pthread_cond_init (&cond, NULL);
      waiting = go = 0;
      for (int j = 0; j < 3; j++)
	pthread_create (&t[j], NULL, fn, NULL);
      for (int n = 0; n < 3; )
	{
	  pthread_mutex_lock (&m);
	  n = waiting;
	  if (n == 3)
	    {
	      go = 1;
	      pthread_cond_broadcast (&cond);
	    }
	  pthread_mutex_unlock (&m);
	}
      busy += pthread_cond_destroy (&cond) == EBUSY;
      for (int j = 0; j < 3; j++)
	pthread_join (t[j], NULL);
    }
  printf ("%s: pthread_cond_destroy() after pthread_cond_broadcast() failed with EBUSY %d times of %d, expected 0\n",
	  busy ? "BUG" : "ok", busy, ROUNDS);
  return 0;
}
