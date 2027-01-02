/* A periodic timer must go on after its signal was ignored for a while. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

static volatile int count;
static void handler (int sig) { count++; }

int main (void)
{
  sigset_t set;
  struct sigaction ign, act;
  timer_t timer;
  struct sigevent ev;
  setvbuf (stdout, NULL, _IONBF, 0);
  memset (&ign, 0, sizeof ign);
  ign.sa_handler = SIG_IGN;
  memset (&act, 0, sizeof act);
  act.sa_handler = handler;
  sigemptyset (&set);
  sigaddset (&set, SIGUSR1);
  sigaction (SIGUSR1, &act, NULL);
  memset (&ev, 0, sizeof ev);
  ev.sigev_notify = SIGEV_SIGNAL;
  ev.sigev_signo = SIGUSR1;
  timer_create (CLOCK_MONOTONIC, &ev, &timer);
  struct itimerspec it = { { 0, 50000000 }, { 0, 50000000 } };
  sigprocmask (SIG_BLOCK, &set, NULL);
  timer_settime (timer, 0, &it, NULL);
  usleep (300000);
  sigaction (SIGUSR1, &ign, NULL);
  sigaction (SIGUSR1, &act, NULL);
  sigprocmask (SIG_UNBLOCK, &set, NULL);
  count = 0;
  for (int i = 0; i < 20; i++)
    usleep (100000);
  printf ("%s: %d signals in about 2 s from a timer with an interval of 50 ms, expected about 40\n", count > 5 ? "ok" : "BUG", count);
  return 0;
}
