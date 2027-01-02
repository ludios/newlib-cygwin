/* sigset() is the function of System V: its handlers interrupt system calls. */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void h (int s) {}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      int fd[2];
      char c;
      pipe (fd);
      sigset (SIGALRM, h);
      alarm (1);
      int r = read (fd[0], &c, 1);
      printf ("ok: read() = %d, %s\n", r, strerror (errno));
      _exit (0);
    }
  for (int i = 0; i < 40; i++, usleep (100000))
    if (waitpid (pid, NULL, WNOHANG) == pid)
      return 0;
  printf ("BUG: read() still waits 3 s after SIGALRM with a handler of sigset(); expected: EINTR\n");
  kill (pid, SIGKILL);
  return 0;
}
