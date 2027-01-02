/* A blocked signal that arrives just when sigtimedwait() times out must stay blocked. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <sys/wait.h>

int main (int argc, char **argv)
{
  int seconds = argc > 1 ? atoi (argv[1]) : 20;
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      sigset_t set;
      struct timespec ts = { 0, 0 };
      long got = 0;
      sigemptyset (&set);
      sigaddset (&set, SIGUSR1);	/* blocked all the time, default action: terminate */
      sigprocmask (SIG_BLOCK, &set, NULL);
      for (time_t end = time (NULL) + seconds; time (NULL) < end; )
	if (sigtimedwait (&set, NULL, &ts) == SIGUSR1)
	  got++;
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
      for (volatile int i = rand () % 30000; i > 0; i--);
    }
  if (WIFSIGNALED (status))
    printf ("BUG: the blocked SIGUSR1 killed the process that uses sigtimedwait(): signal %d, after %ld signals\n", WTERMSIG (status), sent);
  else
    printf ("ok: no process was killed, status %x, sent %ld\n", status, sent);
  return 0;
}
