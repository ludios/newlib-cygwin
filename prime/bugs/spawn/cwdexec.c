/* spawnlp() must not run a program in the current directory if that is not in PATH. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <process.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("/tmp/cwdexec", 0755); chdir ("/tmp/cwdexec");
  FILE *f = fopen ("myprog", "w"); fputs ("#!/bin/sh\necho I ran from $PWD\n", f); fclose (f); chmod ("myprog", 0755);
  setenv ("PATH", "/usr/bin:/bin", 1);
  int r;
  char *av[] = { "myprog", NULL };
  errno = 0;
  r = spawnvp (_P_WAIT, "myprog", (const char * const *) av);
  printf ("%s spawnvp: %d, %s (expected -1, ENOENT)\n", r == -1 ? "ok " : "BUG", r, strerror (errno));
  errno = 0;
  r = spawnlp (_P_WAIT, "myprog", "myprog", NULL);
  printf ("%s spawnlp: %d, %s (expected -1, ENOENT)\n", r == -1 ? "ok " : "BUG", r, strerror (errno));
  errno = 0;
  extern char **environ;
  r = spawnlpe (_P_WAIT, "myprog", "myprog", NULL, environ);
  printf ("%s spawnlpe: %d, %s (expected -1, ENOENT)\n", r == -1 ? "ok " : "BUG", r, strerror (errno));
  return 0;
}
