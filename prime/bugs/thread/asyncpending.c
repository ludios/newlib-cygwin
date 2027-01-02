/* A cancellation that is pending must be acted upon when a thread enables
   asynchronous cancellation. */
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

static volatile int ended, ready, go;
static void handler (void *arg) { ended = 1; }

static void *
fn (void *arg)
{
  int old;
  pthread_cleanup_push (handler, NULL);
  pthread_setcancelstate (PTHREAD_CANCEL_DISABLE, &old);
  pthread_setcanceltype (PTHREAD_CANCEL_ASYNCHRONOUS, &old);
  ready = 1;
  while (!go)
    ;
  pthread_setcancelstate (PTHREAD_CANCEL_ENABLE, &old);
  for (;;)
    ;		/* compute */
  pthread_cleanup_pop (1);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  while (!ready)
    usleep (1000);
  pthread_cancel (t);
  go = 1;
  for (int i = 0; i < 30 && !ended; i++)
    usleep (100000);
  printf ("%s: 3 s after enabling it, the thread with a pending cancellation %s, expected it to end\n",
	  ended ? "ok" : "BUG", ended ? "has ended" : "still runs");
  _exit (0);
}
