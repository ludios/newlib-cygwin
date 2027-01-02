/* Runs on Linux, too. */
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
  if (argc == 0 || (argc == 1 && !argv[0][0])) { printf ("ok  new program got argc %d\n", argc); return 0; }
  pid_t p = fork ();
  if (!p)
    {
      char *none[] = { NULL };
      execve ("/proc/self/exe", none, environ);
      printf ("BUG execve() with an empty argv[]: %s (expected to run the program)\n", strerror (errno));
      _exit (1);
    }
  waitpid (p, 0, 0);
  return 0;
}
