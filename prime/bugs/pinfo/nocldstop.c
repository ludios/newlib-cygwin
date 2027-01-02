// waitpid() that already waits must return when the child stops (WUNTRACED) or
// continues (WCONTINUED), no matter whether the parent wants SIGCHLD for that.
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void check (int options, int flags, const char *what)
{
  int p[2];
  pipe (p);
  pid_t waiter = fork ();	// a child waits, so that we can tell if it hangs
  if (!waiter)
    {
      int status;
      struct sigaction sa = { 0 };
      sa.sa_handler = SIG_DFL; sa.sa_flags = flags;
      sigaction (SIGCHLD, &sa, NULL);
      pid_t pid = fork ();
      if (!pid) for (;;) pause ();
      if (options == WCONTINUED)
	{
	  usleep (300000);
	  kill (pid, SIGSTOP);
	  waitpid (pid, &status, WUNTRACED);
	}
      write (p[1], &pid, sizeof pid);
      pid_t res = waitpid (pid, &status, options);
      _exit (res == pid && (options == WUNTRACED ? WIFSTOPPED (status) : WIFCONTINUED (status)) ? 0 : 1);
    }
  pid_t pid;
  read (p[0], &pid, sizeof pid);
  sleep (1);
  kill (pid, options == WUNTRACED ? SIGSTOP : SIGCONT);
  int status = 0, done = 0;
  for (int i = 0; i < 500 && !(done = waitpid (waiter, &status, WNOHANG) == waiter); i++)
    usleep (10000);
  printf ("%s %s: waitpid() %s\n", done && !status ? "ok" : "BUG", what,
	  !done ? "didn't return within 5 s" : status ? "returned something else" : "returned the child");
  if (!done) { kill (waiter, SIGKILL); waitpid (waiter, NULL, 0); }
  kill (pid, SIGKILL);
  close (p[0]); close (p[1]);
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  check (WUNTRACED, 0, "WUNTRACED");
  check (WUNTRACED, SA_NOCLDSTOP, "WUNTRACED with SA_NOCLDSTOP");
  check (WCONTINUED, 0, "WCONTINUED");
  return 0;
}
