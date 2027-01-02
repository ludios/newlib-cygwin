/* waitpid() for a process group */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/wait.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);

  pid_t pid = fork ();
  if (!pid) { usleep (300000); _exit (7); }
  setpgid (pid, pid);
  int st = -1;
  errno = 0;
  pid_t r = waitpid (-pid, &st, 0);
  printf ("%s: waitpid (-%d) returns %d, status %x, %s (expected %d, status 700)\n", r == pid ? "ok" : "BUG", pid, r, st, strerror (errno), pid);
  waitpid (pid, NULL, 0);
  return 0;
}
