/* After sigwaitinfo() failed with EINTR, a blocked signal must stay blocked. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>

static void alrm (int sig) { }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      sigset_t set, pending;
      signal (SIGALRM, alrm);
      sigemptyset (&set);
      sigaddset (&set, SIGUSR1);
      sigprocmask (SIG_BLOCK, &set, NULL);
      alarm (1);
      int r = sigwaitinfo (&set, NULL);
      printf ("sigwaitinfo returned %d, errno %d (EINTR is %d)\n", r, errno, EINTR);
      kill (getpid (), SIGUSR1);	/* blocked, so it must stay pending */
      sigpending (&pending);
      printf ("SIGUSR1 pending: %d (should be 1)\n", sigismember (&pending, SIGUSR1));
      _exit (sigismember (&pending, SIGUSR1) ? 0 : 1);
    }
  int status;
  waitpid (pid, &status, 0);
  if (status)
    printf ("BUG: child ended with status 0x%x, signal %d, expected 0\n", status, WTERMSIG (status));
  else
    printf ("ok: SIGUSR1 stayed blocked and pending\n");
  return 0;
}
