/* A program reads SIGUSR1 from a nonblocking signalfd, as event loops do. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <poll.h>
#include <time.h>
#include <sys/signalfd.h>
#include <sys/wait.h>

int main (int argc, char **argv)
{
  int seconds = argc > 1 ? atoi (argv[1]) : 20;
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      sigset_t set;
      long got = 0;
      struct signalfd_siginfo si;
      sigemptyset (&set);
      sigaddset (&set, SIGUSR1);	/* blocked all the time, default action: terminate */
      sigprocmask (SIG_BLOCK, &set, NULL);
      int fd = signalfd (-1, &set, SFD_NONBLOCK);
      for (time_t end = time (NULL) + seconds; time (NULL) < end; )
	{
	  struct pollfd p = { fd, POLLIN };
	  poll (&p, 1, 100);
	  while (read (fd, &si, sizeof si) == sizeof si)
	    got++;
	}
      printf ("received %ld\n", got);
      _exit (0);
    }
  sleep (1);
  int status;
  long sent = 0;
  while (waitpid (pid, &status, WNOHANG) == 0)
    {
      kill (pid, SIGUSR1);
      sent++;
      for (volatile int i = rand () % 300000; i > 0; i--);
    }
  if (WIFSIGNALED (status))
    printf ("BUG: the blocked SIGUSR1 killed the process that reads it from a signalfd: signal %d, after %ld signals\n", WTERMSIG (status), sent);
  else
    printf ("ok: no process was killed, status %x, sent %ld\n", status, sent);
  return 0;
}
