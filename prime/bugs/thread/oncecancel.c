/* If a thread is cancelled in the function of pthread_once(), the next call
   must run the function. */
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

static pthread_once_t once = PTHREAD_ONCE_INIT;
static volatile int calls, done;

static void
init (void)
{
  if (++calls == 1)
    for (;;)
      pause ();
}

static void *
fn (void *arg)
{
  pthread_once (&once, init);
  done = 1;
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t a, b;
  pthread_create (&a, NULL, fn, NULL);
  usleep (200000);
  pthread_cancel (a);
  pthread_join (a, NULL);
  pthread_create (&b, NULL, fn, NULL);
  for (int i = 0; i < 30 && !done; i++)
    usleep (100000);
  printf ("%s: the second pthread_once() %s, and the function was called %d times, expected 2\n",
	  done && calls == 2 ? "ok" : "BUG", done ? "returned" : "hangs", calls);
  _exit (0);
}
