/* cause in signal.cc: sigwait() and another signal with a handler */
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
static void h (int s) { write (1, "handler called\n", 15); }
int main (void)
{
  int st, k;
  pid_t pid = fork ();
  if (!pid)
    {
      sigset_t s; int x;
      signal (SIGALRM, h);
      sigemptyset (&s); sigaddset (&s, SIGUSR2);
      sigprocmask (SIG_BLOCK, &s, 0);
      alarm (1);
      sigwait (&s, &x);
      _exit (0);
    }
  sleep (3);
  kill (pid, SIGKILL);
  for (k = 0; k < 30 && waitpid (pid, &st, WNOHANG) != pid; k++) usleep (100000);
  printf ("%s\n", k == 30 ? "BUG: SIGKILL has no effect" : "killed");
  return 0;
}
