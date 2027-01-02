/* sigwaitinfo() with an invalid pointer must fail with EFAULT. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  pipe (p);
  pid_t pid = fork ();
  if (pid == 0)
    {
      sigset_t set;
      sigemptyset (&set);
      sigaddset (&set, SIGUSR1);
      sigprocmask (SIG_BLOCK, &set, NULL);
      kill (getpid (), SIGUSR1);
      int r = sigwaitinfo (&set, (siginfo_t *) 8);
      int res[2] = { r, errno };
      write (p[1], res, sizeof res);
      _exit (0);
    }
  int status, i, res[2];
  for (i = 0; i < 50 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  if (i == 50)
    {
      printf ("BUG: sigwaitinfo() with an invalid info pointer hangs, expected EFAULT\n");
      kill (pid, SIGKILL);
      for (i = 0; i < 30 && waitpid (pid, &status, WNOHANG) == 0; i++)
	usleep (100000);
      printf ("%s\n", i == 30 ? "BUG: even SIGKILL doesn't end the process" : "SIGKILL ended it");
    }
  else
    {
      read (p[0], res, sizeof res);
      printf ("%s: sigwaitinfo returned %d, errno %d (EFAULT is %d)\n", res[0] == -1 && res[1] == EFAULT ? "ok" : "BUG", res[0], res[1], EFAULT);
    }
  return 0;
}
