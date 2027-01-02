/* After rewinddir(), readdir() must show the current contents of the directory. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <dirent.h>
#include <sys/wait.h>

static int
has (DIR *d, int n)
{
  int r = 0;
  struct dirent *e;
  while ((e = readdir (d)))
    r |= atoi (e->d_name) == n;
  return r;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DIR *d = opendir ("/proc");
  has (d, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      pause ();
      _exit (0);
    }
  rewinddir (d);
  int r = has (d, pid);
  printf ("%s: after rewinddir(), /proc shows the new process: %d, expected 1\n", r ? "ok" : "BUG", r);
  kill (pid, SIGKILL);
  waitpid (pid, NULL, 0);
  rewinddir (d);
  has (d, 0);
  d = opendir ("/proc/self/fd");
  has (d, 0);
  int fd = fcntl (0, F_DUPFD, 50);
  rewinddir (d);
  r = has (d, fd);
  printf ("%s: after rewinddir(), /proc/self/fd shows the new descriptor: %d, expected 1\n", r ? "ok" : "BUG", r);
  return 0;
}
