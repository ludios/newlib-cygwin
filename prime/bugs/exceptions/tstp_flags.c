/* Stopping must not change the program's settings for SIGTSTP. */
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int st;
  pid_t pid = fork ();
  if (!pid)
    {
      struct sigaction sa = { .sa_handler = SIG_DFL, .sa_flags = SA_ONSTACK }, o;
      sigemptyset (&sa.sa_mask);
      sigaddset (&sa.sa_mask, SIGUSR2);
      sigaction (SIGTSTP, &sa, NULL);
      raise (SIGTSTP);
      sigaction (SIGTSTP, NULL, &o);
      int ok = sigismember (&o.sa_mask, SIGUSR2) && o.sa_flags & SA_ONSTACK;
      printf ("%s: after the stop, sa_mask has SIGUSR2: %d, sa_flags has SA_ONSTACK: %d; expected: 1, 1\n", ok ? "ok" : "BUG", sigismember (&o.sa_mask, SIGUSR2), !!(o.sa_flags & SA_ONSTACK));
      _exit (0);
    }
  waitpid (pid, &st, WUNTRACED);
  usleep (100000);
  kill (pid, SIGCONT);
  waitpid (pid, &st, 0);
  return 0;
}
