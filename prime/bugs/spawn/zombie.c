/* A posix_spawn() that fails must not leave a child. Runs on Linux, too. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char *av[] = { "x", NULL };
  int left = 0, e = 0;
  for (int i = 0; i < 10; i++)
    {
      pid_t p = -1;
      e = posix_spawn (&p, "/nonexistent", NULL, NULL, av, environ);
    }
  sleep (1);
  int st; pid_t w;
  while ((w = waitpid (-1, &st, WNOHANG)) > 0) left++;
  printf ("%s 10 failed calls of posix_spawn() (%s) left %d children (expected 0)\n", left ? "BUG" : "ok ", strerror (e), left);
  return 0;
}
