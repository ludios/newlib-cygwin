/* Two interval timers with the same signal: both must go on.  */
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static volatile int hits, hits_of[2];
static void on_alarm (int sig) { hits++; }
static void count (int sig, siginfo_t *si, void *uc)
{
  hits_of[si->si_value.sival_int]++;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = {.sa_handler = on_alarm, .sa_flags = SA_RESTART};
  sigaction (SIGALRM, &sa, NULL);
  timer_t t[2];
  for (int i = 0; i < 2; i++)
    {
      struct sigevent ev = {.sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGALRM};
      ev.sigev_value.sival_int = i;
      timer_create (CLOCK_MONOTONIC, &ev, &t[i]);
      struct itimerspec it = {{0, 20000000}, {0, 20000000}};
      timer_settime (t[i], 0, &it, NULL);
    }
  for (struct timespec ts = {5, 0}; nanosleep (&ts, &ts); );
  /* now find out which ones still send signals */
  struct sigaction si = {.sa_sigaction = count, .sa_flags = SA_RESTART | SA_SIGINFO};
  sigaction (SIGALRM, &si, NULL);
  for (struct timespec ts = {1, 0}; nanosleep (&ts, &ts); );
  printf ("%s: two timers of 20 ms, after 5 s: %d and %d signals in 1 s, expected about 50 each\n",
	  hits_of[0] && hits_of[1] ? "ok" : "BUG", hits_of[0], hits_of[1]);
  return 0;
}
