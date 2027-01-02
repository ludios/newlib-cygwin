/* SIGTSTP with its default action must not stop a process whose process group
   is orphaned, such as a session leader. */
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int sigs[] = { SIGTSTP, SIGTTIN, SIGTTOU };
  const char *names[] = { "SIGTSTP", "SIGTTIN", "SIGTTOU" };
  for (int i = 0; i < 3; i++)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  setsid ();
	  raise (sigs[i]);
	  _exit (7);
	}
      int st;
      waitpid (pid, &st, WUNTRACED);
      if (WIFSTOPPED (st))
	{
	  printf ("BUG: %s stopped the leader of a session; expected: no effect, as its process group is orphaned\n", names[i]);
	  kill (pid, SIGKILL);
	  waitpid (pid, &st, 0);
	}
      else
	printf ("ok: %s didn't stop it, exit code %d\n", names[i], WEXITSTATUS (st));
    }
  return 0;
}
