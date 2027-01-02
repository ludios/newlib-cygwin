/* If a thread is cancelled in a handler which pthread_cleanup_pop (1) runs, the
   handler must not run again, and it must be possible to join the thread. */
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

static volatile int runs, joined;
static int fds[2];

static void
handler (void *arg)
{
  runs++;
  close (fds[1]);	/* a cancellation point */
}

static void *
fn (void *arg)
{
  pthread_cleanup_push (handler, NULL);
  while (!*(volatile int *) arg)
    ;			/* no cancellation point */
  pthread_cleanup_pop (1);
  return NULL;
}

static void *
join (void *arg)
{
  pthread_join (*(pthread_t *) arg, NULL);
  joined = 1;
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t, j;
  volatile int go = 0;
  pipe (fds);
  pthread_create (&t, NULL, fn, (void *) &go);
  usleep (200000);
  pthread_cancel (t);
  go = 1;
  pthread_create (&j, NULL, join, &t);
  for (int i = 0; i < 30 && !joined; i++)
    usleep (100000);
  printf ("%s: the cleanup handler ran %d times, expected 1\n", runs == 1 ? "ok" : "BUG", runs);
  printf ("%s: pthread_join() %s\n", joined ? "ok" : "BUG", joined ? "returned" : "didn't return in 3 s");
  _exit (0);
}
