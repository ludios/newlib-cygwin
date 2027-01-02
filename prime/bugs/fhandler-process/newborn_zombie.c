/* /proc/PID/stat must not show a running process as a zombie, just because it
   has started after the last look at any /proc/PID/stat. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>

static char
state (pid_t pid, int *threads)
{
  char path[64], buf[1000] = "", c = '?';
  sprintf (path, "/proc/%d/stat", pid);
  int fd = open (path, O_RDONLY);
  read (fd, buf, sizeof buf - 1);
  close (fd);
  char *p = strrchr (buf, ')');
  if (p)
    sscanf (p + 1, " %c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %*u %*u %*u %*u %*d %*d %d", &c, threads);
  return c;
}

int
main ()
{
  int i, threads, wrong = 0, wrong_self = 0;
  char c = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  for (i = 0; i < 50; i++)
    {
      int fds[2], t;
      char own;
      pipe (fds);
      state (getpid (), &t);		/* e.g. a monitor looks at all processes */
      pid_t pid = fork ();
      if (!pid)
	{
	  own = state (getpid (), &t);
	  write (fds[1], &own, 1);
	  pause ();
	}
      char s = state (pid, &t);
      if (s == 'Z' || s == 'X')
	{
	  wrong++;
	  c = s;
	  threads = t;
	}
      read (fds[0], &own, 1);
      if (own == 'Z')
	wrong_self++;
      kill (pid, SIGKILL);
      waitpid (pid, NULL, 0);
      close (fds[0]);
      close (fds[1]);
    }
  if (wrong || wrong_self)
    printf ("BUG: %d of %d new children, which were running, had the state '%c' and %d threads, and %d read 'Z' as their own state, expected 'R' or 'S'\n", wrong, i, c, threads, wrong_self);
  else
    printf ("ok\n");
}
