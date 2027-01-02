/* kill (0, sig) signals the whole process group, whatever the controlling terminals are. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>

static volatile int count;
static void handler (int sig) { count++; }

int main (void)
{
  int p[2], status;
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  int m = posix_openpt (O_RDWR | O_NOCTTY);
  grantpt (m);
  unlockpt (m);
  char *name = ptsname (m);
  pid_t pid = fork ();
  if (pid == 0)
    {
      setsid ();
      signal (SIGUSR1, handler);
      pid_t child = fork ();
      if (child == 0)
	{
	  sleep (3);
	  _exit (count);
	}
      int s = open (name, O_RDWR);	/* becomes the controlling terminal of the session */
      usleep (500000);
      kill (0, SIGUSR1);
      waitpid (child, &status, 0);
      int res[2] = { count, WEXITSTATUS (status) };
      write (p[1], res, sizeof res);
      _exit (0);
    }
  int res[2];
  read (p[0], res, sizeof res);
  printf ("%s: kill (0, SIGUSR1): the caller got %d signals, its child in the same group %d, expected 1 and 1\n", res[1] == 1 ? "ok" : "BUG", res[0], res[1]);
  return 0;
}
