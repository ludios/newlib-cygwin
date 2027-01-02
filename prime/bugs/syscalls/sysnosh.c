/* system() returns 127 instead of 127 << 8 if /bin/sh can't be started. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("empty.root", 0755);
  if (chroot ("empty.root") || chdir ("/")) { perror ("chroot"); return 1; }
  int r = system ("exit 0");
  printf ("%s: system() without /bin/sh returned 0x%x, for which WIFEXITED is %d and WEXITSTATUS %d, expected 0x7f00 (1 and 127)\n", r == 0x7f00 ? "ok" : "BUG", r, !!WIFEXITED (r), WEXITSTATUS (r));
  return 0;
}
