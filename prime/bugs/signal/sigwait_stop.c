/* A process in sigwait() is stopped and continued, then gets its signal. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      sigset_t set;
      int sig = -1;
      sigemptyset (&set);
      sigaddset (&set, SIGTERM);
      sigprocmask (SIG_BLOCK, &set, NULL);
      _exit (sigwait (&set, &sig) == 0 && sig == SIGTERM ? 0 : 1);
    }
  int status, i;
  sleep (1);
  kill (pid, SIGTSTP);
  for (i = 0; i < 20 && waitpid (pid, &status, WNOHANG | WUNTRACED) == 0; i++)
    usleep (100000);
  printf ("SIGTSTP %s the process\n", i < 20 ? "stopped" : "didn't stop");
  kill (pid, SIGCONT);
  usleep (500000);
  kill (pid, SIGTERM);
  for (i = 0; i < 50 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  if (i < 50)
    printf ("ok: sigwait returned after SIGTSTP, SIGCONT and SIGTERM, status %x\n", status);
  else
    {
      kill (pid, SIGKILL);
      for (i = 0; i < 30 && waitpid (pid, &status, WNOHANG) == 0; i++)
	usleep (100000);
      printf ("BUG: sigwait hangs after SIGTSTP, SIGCONT and SIGTERM, and %s\n", i < 30 ? "only SIGKILL helps" : "even SIGKILL doesn't end the process");
    }
  return 0;
}
