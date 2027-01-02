/* A timer whose signal is ignored gets re-armed all the time.  */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int pfd[2];
  pipe (pfd);
  pid_t pid = fork ();
  if (!pid)
    {
      signal (SIGUSR1, argc > 1 ? SIG_DFL : SIG_IGN);
      timer_t t;
      struct sigevent ev = {.sigev_notify = SIGEV_SIGNAL,
	.sigev_signo = argc > 1 ? SIGURG : SIGUSR1};
      struct itimerspec it = {{0, 0}, {1, 0}};
      timer_create (CLOCK_REALTIME, &ev, &t);
      for (int i = 0; i < 500000; i++)
	{
	  timer_settime (t, TIMER_ABSTIME, &it, NULL);
	  for (volatile int n = rand () % 20000; n > 0; n--)
	    ;
	  if (i % 1000 == 0)
	    write (pfd[1], &i, sizeof i);
	}
      _exit (0);
    }
  close (pfd[1]);
  int i = 0, n;
  fd_set fds;
  for (;;)
    {
      struct timeval tv = {5, 0};
      FD_ZERO (&fds);
      FD_SET (pfd[0], &fds);
      if (select (pfd[0] + 1, &fds, NULL, NULL, &tv) == 0)
	{
	  printf ("BUG: the child hangs after more than %d calls of timer_settime()\n", i);
	  kill (pid, SIGKILL);
	  sleep (2);
	  printf ("after SIGKILL: waitpid() = %d, expected %d\n", waitpid (pid, &n, WNOHANG), pid);
	  _exit (1);
	}
      if (read (pfd[0], &i, sizeof i) <= 0)
	break;
    }
  printf ("ok: the child did %d calls\n", i);
  return 0;
}
