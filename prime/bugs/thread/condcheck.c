/* pthread_cond_wait() with a PTHREAD_MUTEX_ERRORCHECK mutex that isn't locked */
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
#include <unistd.h>

static pthread_mutex_t m = PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP;
static pthread_cond_t c = PTHREAD_COND_INITIALIZER;
static volatile int ret = -1;

static void *
fn (void *arg)
{
  pthread_mutex_lock (&m);
  pthread_mutex_unlock (&m);
  ret = pthread_cond_wait (&c, &m);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  for (int i = 0; i < 20 && ret == -1; i++)
    usleep (100000);
  if (ret == -1)
    printf ("BUG: pthread_cond_wait() waits, expected it to return EPERM (%d)\n", EPERM);
  else
    printf ("%s: pthread_cond_wait() returned %d, expected EPERM (%d)\n", ret == EPERM ? "ok" : "BUG", ret, EPERM);
  _exit (0);
}
