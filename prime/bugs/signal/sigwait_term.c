/* A process that waits in sigwait() for SIGUSR1 gets SIGTERM, SIGKILL, or SIGUSR2 with a handler, then SIGUSR1. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <sys/wait.h>

static volatile sig_atomic_t called;
static void handler (int sig) { called++; }

static pid_t start (int threads)
{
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
      _exit (r == 0 && sig == SIGUSR1 && called ? 3 : 4);
    }
  sleep (1);
  return pid;
}

static int ended (pid_t pid, int *status)
{
  for (int i = 0; i < 40; i++)
    if (waitpid (pid, status, WNOHANG) == pid)
      return 1;
    else
      usleep (100000);
  return 0;
}

int main (void)
{
  int status;
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = start (0);
  kill (pid, SIGTERM);
  if (ended (pid, &status))
    printf ("ok: SIGTERM ended the process in sigwait(), status %x\n", status);
  else
    {
      kill (pid, SIGKILL);
      printf ("BUG: SIGTERM doesn't end a process in sigwait(), expected that it does; SIGKILL after that %s\n", ended (pid, &status) ? "does" : "doesn't, either");
    }
  pid = start (0);
  kill (pid, SIGKILL);
  printf (ended (pid, &status) ? "ok: SIGKILL ended the process in sigwait()\n" : "BUG: SIGKILL doesn't end a process in sigwait(), expected that it does\n");
  pid = start (0);
  kill (pid, SIGUSR2);
  sleep (1);
  kill (pid, SIGUSR1);
  if (ended (pid, &status))
    printf ("%s: sigwait() returned after SIGUSR2 and SIGUSR1, status %x\n", status == 0x300 ? "ok" : "BUG", status);
  else
    printf ("BUG: sigwait() never returns after SIGUSR2 (with a handler) and SIGUSR1\n");
  return 0;
}
