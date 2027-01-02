/* timer_delete() while a signal of the timer is pending, then unblock it.
   On Cygwin, the memory of the timer gets used for something else between.  */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __CYGWIN__
#include <windows.h>
#endif

static void on_signal (int sig, siginfo_t *si, void *uc) { }

static void
child (int fill)
{
  struct sigaction sa = {.sa_sigaction = on_signal, .sa_flags = SA_SIGINFO};
  sigaction (SIGUSR1, &sa, NULL);
  sigset_t set, old;
  sigemptyset (&set);
  sigaddset (&set, SIGUSR1);
  sigprocmask (SIG_BLOCK, &set, &old);
  timer_t t;
  struct sigevent ev = {.sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1};
  struct itimerspec it = {{0, 10000000}, {0, 10000000}};
  timer_create (CLOCK_MONOTONIC, &ev, &t);
  timer_settime (t, 0, &it, NULL);
  usleep (50000);
  timer_delete (t);
#ifdef __CYGWIN__
  char *mine = NULL;
  for (int i = 0; i < 1000 && mine != (char *) t; i++)
    {
      mine = HeapAlloc (GetProcessHeap (), 0, 144);
      memset (mine, fill, 144);
    }
  printf ("  timer was at %p, a block with 0x%02x is there now: %d\n", t, fill,
	  mine == (char *) t);
#endif
  sigprocmask (SIG_SETMASK, &old, NULL);
  usleep (100000);
#ifdef __CYGWIN__
  if (mine == (char *) t)
    for (int i = 0; i < 144; i++)
      if (mine[i] != (char) fill)
	{
	  printf ("  byte %d of the block changed from 0x%02x to 0x%02x\n", i,
		  fill, (unsigned char) mine[i]);
	  _exit (1);
	}
#endif
  _exit (0);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int fill = 0; fill < 256; fill += 0x33)
    {
      pid_t pid = fork ();
      if (!pid)
	child (fill);
      int status = -1, r = 0;
      for (int i = 0; i < 30 && !(r = waitpid (pid, &status, WNOHANG)); i++)
	usleep (100000);
      if (r == pid && status == 0)
	puts ("ok: the child ended normally");
      else if (r == pid)
	printf ("BUG: the child ended with status 0x%x, expected 0\n", status);
      else
	{
	  puts ("BUG: the child hangs, expected that it ends");
	  kill (pid, SIGKILL);
	}
    }
  _exit (0);
}
