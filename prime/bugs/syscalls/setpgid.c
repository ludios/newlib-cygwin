/* setpgid() accepts process groups that don't exist, and session leaders. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid) _exit (0);
  waitpid (pid, NULL, 0);
  for (int t = 0; t < 2; t++)
    {
      pid_t child = fork ();
      if (!child)
	{
	  if (t) setsid ();
	  errno = 0;
	  int r = setpgid (0, t ? getpgid (getppid ()) : pid);
	  printf ("%s: setpgid (0, %s) returned %d, %s, and the process group is %s, expected -1, %s\n", r == -1 && errno == EPERM ? "ok" : "BUG", t ? "group in another session) of a session leader" : "a group that doesn't exist)", r, strerror (errno), getpgrp () == (t ? getpgid (getppid ()) : pid) ? "that one" : "the old one", strerror (EPERM));
	  _exit (0);
	}
      waitpid (child, NULL, 0);
    }
  return 0;
}
