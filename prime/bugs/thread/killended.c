/* pthread_kill() for a thread that has ended, but wasn't joined yet: its ID is
   still valid, so there is no ESRCH (see the rationale in POSIX). */
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

static void *fn (void *arg) { return NULL; }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  usleep (500000);
  int r = pthread_kill (t, SIGUSR1);
  printf ("%s: pthread_kill() returned %d (%s), expected 0\n", r ? "BUG" : "ok", r, strerror (r));
  return 0;
}
