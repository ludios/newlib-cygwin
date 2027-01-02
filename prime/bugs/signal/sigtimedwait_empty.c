/* sigtimedwait() with an empty set must time out. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>
#include <time.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  pipe (p);
  pid_t pid = fork ();
  if (pid == 0)
    {
      sigset_t set;
      struct timespec ts = { 0, 200000000 };
      sigemptyset (&set);
      int r = sigtimedwait (&set, NULL, &ts);
      int res[2] = { r, errno };
      write (p[1], res, sizeof res);
      _exit (0);
    }
  int status, i, res[2];
  for (i = 0; i < 50 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  if (i == 50)
    {
      printf ("BUG: sigtimedwait (empty set, 0.2 s) still waits after 5 s, expected EAGAIN\n");
      kill (pid, SIGKILL);
    }
  else
    {
      read (p[0], res, sizeof res);
      printf ("%s: sigtimedwait returned %d, errno %d (EAGAIN is %d)\n", res[0] == -1 && res[1] == EAGAIN ? "ok" : "BUG", res[0], res[1], EAGAIN);
    }
  return 0;
}
