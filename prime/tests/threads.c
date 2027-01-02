/* threads.c: locks that threads share */

#include "test.h"

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static int owners;

static void *
lock_for_a_moment (void *seed)
{
  unsigned int random = *(unsigned int *) seed;
  for (double end = now () + 3000; now () < end; )
    {
      struct timespec time;
      clock_gettime (CLOCK_REALTIME, &time);
      time.tv_nsec += rand_r (&random) % 4 * 1000000;
      if (time.tv_nsec >= 1000000000)
	{
	  time.tv_sec++;
	  time.tv_nsec -= 1000000000;
	}
      int error = pthread_mutex_timedlock (&mutex, &time);
      CHECK (error == 0 || error == ETIMEDOUT);
      if (error == 0)
	{
	  CHECK (__sync_add_and_fetch (&owners, 1) == 1);
	  spin_ms (rand_r (&random) % 4);
	  CHECK (__sync_sub_and_fetch (&owners, 1) == 0);
	  CHECK (pthread_mutex_unlock (&mutex) == 0);
	}
    }
  return NULL;
}

RARE (mutex_timeout, 20, "a mutex only has one owner, also after a timeout")
{
  unsigned int seeds[] = { 1, 2, 3 };
  pthread_t threads[3];
  for (int i = 0; i < 3; i++)
    {
      threads[i] = start_thread (lock_for_a_moment, &seeds[i]);
    }
  for (int i = 0; i < 3; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}
