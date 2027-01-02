#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1) { printf ("pid %d\n", getpid ()); FILE *f = fopen ("/tmp/killperm.pid", "w"); fprintf (f, "%d", getpid ()); fclose (f); sleep (25); return 0; }
  int pid; FILE *f = fopen ("/tmp/killperm.pid", "r"); fscanf (f, "%d", &pid);
  int r = kill (pid, SIGTERM);
  printf ("%s: kill (%d of an elevated process, SIGTERM) returns %d, %s (expected -1, EPERM)\n", r == -1 && errno == EPERM ? "ok" : "BUG", pid, r, strerror (errno));
  r = kill (pid, 0);
  printf ("  kill (%d, 0) returns %d, %s\n", pid, r, strerror (errno));
  return 0;
}
