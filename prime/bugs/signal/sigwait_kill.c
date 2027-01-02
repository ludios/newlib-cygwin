/* SIGKILL must end a process that waits with sigfillset() and sigwait(). */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

int main (void)
{
  int p[2], status, i, got[3] = { 0 };
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  pid_t pid = fork ();
  if (pid == 0)
    {
      sigset_t set;
      int sig;
      sigfillset (&set);
      sigprocmask (SIG_BLOCK, &set, NULL);
      for (;;)
	if (sigwait (&set, &sig) == 0)
	  write (p[1], &sig, sizeof sig);
    }
  sleep (1);
  kill (pid, SIGKILL);
  for (i = 0; i < 30 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  if (i < 30)
    printf ("ok: SIGKILL ended the process, status %x\n", status);
  else
    {
      read (p[0], got, sizeof got[0]);
      printf ("BUG: SIGKILL didn't end the process, instead sigwait() returned signal %d (SIGKILL is %d)\n", got[0], SIGKILL);
    }

  pid = fork ();
  if (pid == 0)
    {
      sigset_t set;
      int sig;
      sigfillset (&set);
      sigprocmask (SIG_BLOCK, &set, NULL);
      for (;;)
	if (sigwait (&set, &sig) == 0)
	  write (p[1], &sig, sizeof sig);
    }
  sleep (1);
  kill (pid, SIGSTOP);
  for (i = 0; i < 20 && waitpid (pid, &status, WNOHANG | WUNTRACED) == 0; i++)
    usleep (100000);
  if (i < 20)
    printf ("ok: SIGSTOP stopped the process, status %x\n", status);
  else
    {
      read (p[0], got, sizeof got[0]);
      printf ("BUG: SIGSTOP didn't stop the process, instead sigwait() returned signal %d (SIGSTOP is %d)\n", got[0], SIGSTOP);
    }
  kill (pid, SIGKILL);
  return 0;
}
