/* exp10l() and pow10l() crash, because <math.h> declares them for float. */
#include <math.h>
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
      volatile long double x = 3, r = exp10l (x);
      _exit (r == 1000 ? 0 : 1);
    }
  int status;
  waitpid (pid, &status, 0);
  if (WIFSIGNALED (status))
    printf ("BUG: exp10l (3.0L) crashes with signal %d, expected 1000\n", WTERMSIG (status));
  else if (WEXITSTATUS (status))
    printf ("BUG: exp10l (3.0L) != 1000\n");
  else
    printf ("ok: exp10l (3.0L) = 1000\n");
}
