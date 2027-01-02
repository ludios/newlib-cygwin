/* sem_timedwait() is a cancellation point, also if it doesn't have to wait. */
#include <stdio.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>
#include <unistd.h>

static volatile int ended;
static void handler (void *arg) { ended = 1; }

static void *
fn (void *arg)
{
  sem_t sem;
  struct timespec ts = { time (NULL) + 1000, 0 };
  sem_init (&sem, 0, 1);
  pthread_cleanup_push (handler, NULL);
  for (;;)
    {
      sem_timedwait (&sem, &ts);
      sem_post (&sem);
    }
  pthread_cleanup_pop (1);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  usleep (200000);
  pthread_cancel (t);
  for (int i = 0; i < 30 && !ended; i++)
    usleep (100000);
  printf ("%s: 3 s after pthread_cancel(), the thread that calls sem_timedwait() all the time %s, expected it to end\n",
	  ended ? "ok" : "BUG", ended ? "has ended" : "still runs");
  _exit (0);
}
