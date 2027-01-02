/* A signal is ignored for a moment while one of an interval timer is pending.  */
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static volatile int hits;
static void on_signal (int sig) { hits++; }

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = {.sa_handler = on_signal}, ign = {.sa_handler = SIG_IGN};
  sigaction (SIGUSR1, &sa, NULL);
  sigset_t set, old;
  sigemptyset (&set);
  sigaddset (&set, SIGUSR1);
  timer_t t;
  struct sigevent ev = {.sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1};
  timer_create (CLOCK_MONOTONIC, &ev, &t);
  struct itimerspec it = {{0, 50000000}, {0, 50000000}};

  sigprocmask (SIG_BLOCK, &set, &old);
  timer_settime (t, 0, &it, NULL);
  usleep (200000);
  sigaction (SIGUSR1, &ign, NULL);
  sigaction (SIGUSR1, &sa, NULL);
  sigprocmask (SIG_SETMASK, &old, NULL);
  hits = 0;
  for (struct timespec ts = {1, 0}; nanosleep (&ts, &ts); );
  printf ("%s: SIG_IGN while pending: then %d signals of the 50 ms timer in 1 s, expected about 20\n",
	  hits > 2 ? "ok" : "BUG", hits);
  return 0;
}
