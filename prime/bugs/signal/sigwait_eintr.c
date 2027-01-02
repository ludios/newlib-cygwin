/* sigwait(): a signal with a handler arrives while waiting for another one. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>

static volatile sig_atomic_t called;
static void handler (int sig) { called++; }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  pipe (p);
  pid_t pid = fork ();
  if (pid == 0)
    {
      sigset_t set;
      int sig = -1;
      signal (SIGUSR2, handler);
      sigemptyset (&set);
      sigaddset (&set, SIGUSR1);
      sigprocmask (SIG_BLOCK, &set, NULL);
      int r = sigwait (&set, &sig);
      char buf[100];
      int n = sprintf (buf, "sigwait returned %d, signal %d, handler calls %d", r, sig, called);
      write (p[1], buf, n + 1);
      _exit (0);
    }
  sleep (1);
  kill (pid, SIGUSR2);
  sleep (1);
  kill (pid, SIGUSR1);
  int status, i;
  for (i = 0; i < 50 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  if (i == 50)
    {
      printf ("BUG: sigwait() hangs after SIGUSR2 (with a handler), although SIGUSR1 came too\n");
      kill (pid, SIGKILL);
      for (i = 0; i < 30 && waitpid (pid, &status, WNOHANG) == 0; i++)
	usleep (100000);
      printf ("%s\n", i == 30 ? "BUG: even SIGKILL doesn't end the process" : "SIGKILL ended it");
    }
  else
    {
      char buf[100] = "";
      read (p[0], buf, sizeof buf);
      printf ("ok: %s, status %x\n", buf, status);
    }
  return 0;
}
