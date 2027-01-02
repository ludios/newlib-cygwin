/* setpriority() succeeds for a process or a process group that doesn't exist. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/resource.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid) _exit (0);
  waitpid (pid, NULL, 0);
  for (int which = PRIO_PROCESS; which <= PRIO_PGRP; which++)
    {
      errno = 0;
      int r = setpriority (which, pid, 5);
      printf ("%s: setpriority (%s, PID of an ended process, 5) returned %d, %s, expected -1, %s\n", r == -1 && errno == ESRCH ? "ok" : "BUG", which == PRIO_PROCESS ? "PRIO_PROCESS" : "PRIO_PGRP", r, strerror (errno), strerror (ESRCH));
    }
  return 0;
}
