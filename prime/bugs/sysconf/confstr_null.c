/* confstr() with a null pointer, but a length that isn't 0. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    _exit (confstr (_CS_PATH, NULL, 100) > 0 ? 0 : 1);
  int status;
  waitpid (pid, &status, 0);
  if (WIFSIGNALED (status))
    printf ("BUG: confstr (_CS_PATH, NULL, 100) crashes with signal %d, expected the length of the string\n", WTERMSIG (status));
  else
    printf ("%s: confstr (_CS_PATH, NULL, 100) returned, exit status %d\n", WEXITSTATUS (status) ? "BUG" : "ok", WEXITSTATUS (status));
  return 0;
}
