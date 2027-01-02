/* While a thread's cleanup handler runs, pthread_cancel(), pthread_detach() and
   pthread_tryjoin_np() must not wait for it. */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <string.h>

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static volatile int done;
static const char *what;

static void
handler (void *arg)
{
  pthread_mutex_lock (&m);	/* until main lets go of it */
  pthread_mutex_unlock (&m);
}

static void *
fn (void *arg)
{
  pthread_cleanup_push (handler, NULL);
  for (;;)
    pause ();
  pthread_cleanup_pop (1);
  return NULL;
}

static void *
watch (void *arg)
{
  for (int i = 0; i < 50 && !done; i++)
    usleep (100000);
  printf ("%s: main %s in %s() while it has a mutex that the cleanup handler wants\n",
	  done ? "ok" : "BUG", done ? "didn't hang" : "hangs", what);
  _exit (0);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t, w;
  what = argc > 1 ? argv[1] : "pthread_detach";
  pthread_create (&t, NULL, fn, NULL);
  usleep (200000);
  pthread_create (&w, NULL, watch, NULL);
  pthread_mutex_lock (&m);
  pthread_cancel (t);
  usleep (300000);
  if (!strcmp (what, "pthread_detach"))
    pthread_detach (t);
  else if (!strcmp (what, "pthread_cancel"))
    pthread_cancel (t);
  else
    pthread_tryjoin_np (t, NULL);
  pthread_mutex_unlock (&m);
  done = 1;
  pthread_join (w, NULL);
  return 0;
}
