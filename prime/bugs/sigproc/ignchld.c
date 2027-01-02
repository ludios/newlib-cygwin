/* wait() with SIGCHLD ignored */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGCHLD, SIG_IGN);
  int n = 0, st = -1;
  for (int i = 0; i < 20; i++)
    {
      pid_t pid = fork ();
      if (!pid) { usleep (50000); _exit (3); }
      pid_t r = waitpid (-1, &st, 0);
      if (r != -1 || errno != ECHILD) n++;
    }
  printf ("%s: with SIGCHLD ignored, waitpid() returned a child in %d of 20 cases (expected 0: always -1, ECHILD)\n", n ? "BUG" : "ok", n);
  return 0;
}
