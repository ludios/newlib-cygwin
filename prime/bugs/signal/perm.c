/* kill() and a process that may not be signalled. Run "perm server" elevated, and "perm" normally meanwhile. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>

static volatile int count;
static void handler (int sig) { count++; }

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      FILE *f = fopen ("/tmp/perm.pid", "w");
      fprintf (f, "%d", getpid ());
      fclose (f);
      signal (SIGURG, handler);
      for (int i = 0; i < 25; i++)
	sleep (1);
      printf ("server got %d signals\n", count);
      return 0;
    }
  int pid = 0, r, e, status;
  for (int i = 0; i < 100 && !pid; i++)
    {
      FILE *f = fopen ("/tmp/perm.pid", "r");
      if (f)
	{
	  fscanf (f, "%d", &pid);
	  fclose (f);
	}
      usleep (100000);
    }
  unlink ("/tmp/perm.pid");
  errno = 0;
  r = kill (pid, SIGURG);
  e = errno;
  printf ("%s: kill (%d, SIGURG), which is not allowed, returned %d, errno %d (%s), expected EPERM (%d)\n", r == -1 && e == EPERM ? "ok" : "BUG", pid, r, e, strerror (e), EPERM);
  errno = 0;
  r = kill (pid, 0);
  e = errno;
  printf ("%s: kill (%d, 0) returned %d, errno %d, expected EPERM\n", r == -1 && e == EPERM ? "ok" : "BUG", pid, r, e);
  union sigval v = { 0 };
  errno = 0;
  r = sigqueue (pid, SIGURG, v);
  e = errno;
  printf ("%s: sigqueue (%d, SIGURG) returned %d, errno %d, expected -1, EPERM\n", r == -1 && e == EPERM ? "ok" : "BUG", pid, r, e);
  signal (SIGURG, handler);
  pid_t child = fork ();
  if (child == 0)
    {
      pause ();
      _exit (count);
    }
  usleep (500000);
  errno = 0;
  r = kill (-1, SIGURG);
  e = errno;
  usleep (500000);
  if (waitpid (child, &status, WNOHANG) == 0)
    {
      kill (child, SIGKILL);
      waitpid (child, &status, 0);
    }
  printf ("%s: kill (-1, SIGURG) returned %d, errno %d; the child got %d signals, expected 0, as it could signal some processes\n", r == 0 ? "ok" : "BUG", r, e, WEXITSTATUS (status));
  return 0;
}
