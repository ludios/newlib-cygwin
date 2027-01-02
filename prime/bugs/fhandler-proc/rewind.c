/* rewinddir() on /proc must show the processes that exist now.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <sys/wait.h>

static int
has (DIR *d, pid_t pid)
{
  struct dirent *e;
  while ((e = readdir (d)))
    if (atoi (e->d_name) == pid)
      return 1;
  return 0;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DIR *d = opendir ("/proc");
  has (d, -1);			/* read everything */
  pid_t child = fork ();
  if (!child)
    {
      sleep (20);
      _exit (0);
    }
  sleep (1);
  rewinddir (d);
  int found = has (d, child);
  printf ("%s: after rewinddir(), the new process is %slisted, expected: listed\n", found ? "ok" : "BUG", found ? "" : "not ");
  kill (child, SIGKILL);
  waitpid (child, NULL, 0);
  rewinddir (d);
  found = has (d, child);
  printf ("%s: after it ended, it is %slisted, expected: not listed\n", found ? "BUG" : "ok", found ? "" : "not ");
  DIR *d2 = opendir ("/proc");
  printf ("a new opendir(): %slisted\n", has (d2, child) ? "" : "not ");
}
