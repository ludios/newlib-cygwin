/* Two threads re-arm the same timer at the same time. No call may hang.  */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define N 2
static timer_t t;
static pthread_barrier_t barrier;
static volatile long count[N];

static void *
rearm (void *arg)
{
  unsigned seed = (long) arg;
  struct itimerspec it = {{0, 0}, {1000, 0}};
  for (;;)
    {
      pthread_barrier_wait (&barrier);
      for (volatile int n = rand_r (&seed) % 20000; n > 0; n--)
	;
      timer_settime (t, 0, &it, NULL);
      count[(long) arg]++;
    }
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_barrier_init (&barrier, NULL, N);
  timer_create (CLOCK_MONOTONIC, NULL, &t);
  pthread_t thr;
  for (long i = 0; i < N; i++)
    pthread_create (&thr, NULL, rearm, (void *) i);
  long last = 0;
  for (int s = 0; s < 20; s++)
    {
      sleep (3);
      if (count[0] + count[1] == last)
	{
	  printf ("BUG: after %ld and %ld calls, a timer_settime() hangs for 3 s, expected that it returns\n",
		  count[0], count[1]);
	  _exit (1);
	}
      last = count[0] + count[1];
    }
  printf ("ok: %ld and %ld calls of timer_settime(), none hung\n", count[0], count[1]);
  _exit (0);
}
