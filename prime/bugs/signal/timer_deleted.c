/* Taking the pending signal of a deleted timer must not use the timer's freed memory. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <windows.h>

int main (void)
{
  sigset_t set;
  timer_t timer;
  struct sigevent ev;
  siginfo_t si;
  setvbuf (stdout, NULL, _IONBF, 0);
  sigemptyset (&set);
  sigaddset (&set, SIGUSR1);
  sigprocmask (SIG_BLOCK, &set, NULL);
  memset (&ev, 0, sizeof ev);
  ev.sigev_notify = SIGEV_SIGNAL;
  ev.sigev_signo = SIGUSR1;
  timer_create (CLOCK_MONOTONIC, &ev, &timer);
  struct itimerspec it = { { 0, 0 }, { 0, 50000000 } };
  timer_settime (timer, 0, &it, NULL);
  usleep (300000);
  size_t size = HeapSize (GetProcessHeap (), 0, (void *) timer);
  timer_delete (timer);
  /* Let something else get the memory. */
  char *p = NULL;
  int i;
  for (i = 0; i < 100000 && p != (char *) timer; i++)
    p = HeapAlloc (GetProcessHeap (), 0, size);
  if (p != (char *) timer)
    {
      printf ("couldn't get the memory again\n");
      return 1;
    }
  memset (p, 0, size);
  int r = sigwaitinfo (&set, &si);
  int changed = 0;
  for (i = 0; i < size; i++)
    changed += p[i] != 0;
  printf ("%s: sigwaitinfo() returned %d and changed %d of %zu bytes of the freed memory (after %d allocations), expected 0\n",
	  changed ? "BUG" : "ok", r, changed, size, i);
  return 0;
}
