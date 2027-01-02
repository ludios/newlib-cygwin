/* kill() with a process group, and with odd process IDs. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <sys/wait.h>

static void check (const char *what, int r, int e, int want)
{
  int got = r ? e : 0;
  printf ("%s: %s returned %d, errno %d, expected %s\n", got == want ? "ok" : "BUG", what, r, e, want == 0 ? "0" : want == ESRCH ? "ESRCH" : "EINVAL");
}

int main (void)
{
  int status, r;
  siginfo_t si;
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      setpgid (0, 0);
      _exit (0);
    }
  sleep (2);	/* now the child is a zombie, as nobody has waited for it */
  errno = 0;
  r = kill (pid, 0);
  check ("kill (pid of a zombie, 0)", r, errno, 0);
  errno = 0;
  r = kill (-pid, 0);
  check ("kill (-pid of a zombie, 0)", r, errno, 0);
  errno = 0;
  r = kill (-pid, SIGTERM);
  check ("kill (-pid of a zombie, SIGTERM)", r, errno, 0);
  errno = 0;
  union sigval v = { 0 };
  r = sigqueue (pid, SIGTERM, v);
  check ("sigqueue (pid of a zombie, SIGTERM)", r, errno, 0);
  waitpid (pid, &status, 0);
  errno = 0;
  r = kill (INT_MIN, 0);
  check ("kill (INT_MIN, 0)", r, errno, ESRCH);
  errno = 0;
  r = killpg (-getpid (), 0);
  check ("killpg (-getpid (), 0)", r, errno, EINVAL);
  return 0;
}
