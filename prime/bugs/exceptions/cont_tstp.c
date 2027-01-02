/* SIGCONT must discard a pending SIGTSTP. */
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      sigset_t s;
      sigemptyset (&s);
      sigaddset (&s, SIGTSTP);
      sigprocmask (SIG_BLOCK, &s, 0);
      raise (SIGTSTP);
      raise (SIGCONT);
      sigprocmask (SIG_UNBLOCK, &s, 0);
      _exit (0);
    }
  int st;
  waitpid (pid, &st, WUNTRACED);
  if (WIFSTOPPED (st))
    {
      printf ("BUG: the process stopped, although it got SIGCONT after SIGTSTP\n");
      kill (pid, SIGKILL);
      waitpid (pid, &st, 0);
    }
  else
    printf ("ok: SIGCONT discarded the pending SIGTSTP\n");
  return 0;
}
