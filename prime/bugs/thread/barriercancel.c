/* pthread_barrier_wait() is no cancellation point.  Cancelling a thread in it
   must not stop the other threads. */
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

static pthread_barrier_t barrier;
static volatile int passed;

static void *
fn (void *arg)
{
  pthread_barrier_wait (&barrier);
  __sync_fetch_and_add (&passed, 1);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_barrier_init (&barrier, NULL, 3);
  pthread_t a, b, c;
  pthread_create (&a, NULL, fn, NULL);
  usleep (300000);
  pthread_cancel (a);
  usleep (300000);
  pthread_create (&b, NULL, fn, NULL);
  pthread_create (&c, NULL, fn, NULL);
  for (int i = 0; i < 50 && passed < 3; i++)
    usleep (100000);
  printf ("%s: 3 threads waited at a barrier for 3, one of them was cancelled: %d passed it, expected 3\n",
	  passed == 3 ? "ok" : "BUG", passed);
  _exit (0);
}
