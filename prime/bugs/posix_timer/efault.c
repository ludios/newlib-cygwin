/* An invalid pointer must give EFAULT, and the timer must stay usable.  */
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static const char *what;

static void *
watchdog (void *arg)
{
  sleep (3);
  printf ("BUG: %s hangs, expected that it returns\n", what);
  _exit (1);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGALRM, SIG_IGN);
  struct itimerspec it = {{0, 0}, {100, 0}}, *bad = (struct itimerspec *) 16;
  timer_t t;
  int res;
  timer_create (CLOCK_MONOTONIC, NULL, &t);

  res = timer_settime (t, 0, bad, NULL);
  printf ("%s: timer_settime() with an invalid new value = %d, %s, expected -1, %s\n",
	  res == -1 && errno == EFAULT ? "ok" : "BUG", res, strerror (errno),
	  strerror (EFAULT));
  timer_settime (t, 0, &it, NULL);

  pthread_t wd;
  pthread_create (&wd, NULL, watchdog, NULL);
  if (argc > 1)
    res = timer_settime (t, 0, &it, bad);
  else
    res = timer_gettime (t, bad);
  printf ("%s: %s with an invalid pointer = %d, %s, expected -1, %s\n",
	  res == -1 && errno == EFAULT ? "ok" : "BUG",
	  argc > 1 ? "timer_settime()" : "timer_gettime()", res,
	  strerror (errno), strerror (EFAULT));
  what = "the next timer_gettime()";
  res = timer_gettime (t, &it);
  printf ("ok: the next timer_gettime() returned %d\n", res);
  what = "timer_delete()";
  timer_delete (t);
  puts ("ok: timer_delete() returned");
  _exit (0);
}
