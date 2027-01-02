/* A barrier may be destroyed as soon as pthread_barrier_wait() has returned in
   one thread. */
#include <stdio.h>
#include <errno.h>
#include <pthread.h>

#define ROUNDS 200
static pthread_barrier_t barrier[ROUNDS];
static void *fn (void *arg) { pthread_barrier_wait (arg); return NULL; }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int busy = 0, other = 0, again = 0;
  for (int i = 0; i < ROUNDS; i++)
    {
      pthread_t t[3];
      pthread_barrier_init (&barrier[i], NULL, 4);
      for (int j = 0; j < 3; j++)
	pthread_create (&t[j], NULL, fn, &barrier[i]);
      pthread_barrier_wait (&barrier[i]);
      int r = pthread_barrier_destroy (&barrier[i]);
      for (int j = 0; j < 3; j++)
	pthread_join (t[j], NULL);
      busy += r == EBUSY;
      other += r != EBUSY && r;
      if (r && pthread_barrier_destroy (&barrier[i]))
	again++;
    }
  printf ("%s: pthread_barrier_destroy() after pthread_barrier_wait() failed %d times of %d with EBUSY, and %d times with another error, expected 0; "
	  "after the other threads had ended, it failed again %d times\n",
	  busy || other ? "BUG" : "ok", busy, ROUNDS, other, again);
  return 0;
}
