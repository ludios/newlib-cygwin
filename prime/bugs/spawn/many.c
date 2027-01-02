/* spawnl() with more than 255 arguments. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <process.h>
#include <sys/wait.h>
#define A10 "a","a","a","a","a","a","a","a","a","a"
#define A100 A10,A10,A10,A10,A10,A10,A10,A10,A10,A10
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t p = fork ();
  if (!p)
    {
      int r = spawnl (_P_WAIT, "/bin/true", "true", A100, A100, A100, NULL);
      _exit (r == 0 ? 0 : 99);
    }
  int st; waitpid (p, &st, 0);
  if (WIFSIGNALED (st)) printf ("BUG spawnl() with 300 arguments: killed by %s\n", strsignal (WTERMSIG (st)));
  else printf ("%s spawnl() with 300 arguments: %s\n", WEXITSTATUS (st) ? "BUG" : "ok ", WEXITSTATUS (st) ? "failed or exited early" : "worked");
  return 0;
}
