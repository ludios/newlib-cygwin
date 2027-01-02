/* A signal that arrives during fork() stays blocked in the child */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/wait.h>

static volatile int n;
static void h (int s) { n++; }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = h, .sa_flags = SA_RESTART };
  sigaction (SIGUSR1, &sa, NULL);
  pid_t me = getpid ();
  pid_t killer = fork ();
  if (!killer) for (;;) { if (kill (me, SIGUSR1)) _exit (0); usleep (1000); }
  int bad = 0, runs = 150, failed = 0, inchild = 0;
  for (int i = 0; i < runs; i++)
    {
      pid_t pid = fork ();
      if (pid < 0) { failed++; continue; }
      if (!pid)
	{
	  sigset_t m; sigprocmask (SIG_SETMASK, NULL, &m);
	  int before = n;
	  n = 0;
	  kill (getpid (), SIGUSR1);
	  for (int j = 0; j < 50 && !n; j++) usleep (20000);
	  _exit (sigismember (&m, SIGUSR1) ? 2 : n ? 0 : 1);
	}
      int st;
      while (waitpid (pid, &st, 0) != pid) ;
      if (st) bad++;
      if (bad == 5) { runs = i + 1; break; }
    }
  kill (killer, SIGKILL);
  printf ("%s: in %d of %d children, SIGUSR1 doesn't arrive (expected 0); fork() failed %d times; the parent got %d signals\n", bad ? "BUG" : "ok", bad, runs, failed, n);
  return 0;
}
