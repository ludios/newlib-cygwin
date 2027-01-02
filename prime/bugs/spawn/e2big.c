/* The limit of a command line is 32767 UTF-16 units, not bytes. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <locale.h>
#include <process.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  int n = 12000;
  char *a = malloc (n * 3 + 1), *p = a;
  for (int i = 0; i < n; i++) p = stpcpy (p, "\xe6\x97\xa5");
  const char *cmd = "/cygdrive/c/Windows/System32/whoami.exe";
  const char *av[] = { cmd, a, NULL };
  freopen ("/dev/null", "w", stderr);
  errno = 0;
  int r = spawnv (_P_WAIT, cmd, av);
  printf ("%s a Windows program with an argument of %d Japanese characters (%d bytes): %d, %s (expected to run)\n", r == -1 ? "BUG" : "ok ", n, n * 3, r, strerror (errno));
  memset (a, 'x', 30000); a[30000] = 0; errno = 0;
  r = spawnv (_P_WAIT, cmd, av);
  printf ("with 30000 x: %d, %s\n", r, strerror (errno));
  return 0;
}
