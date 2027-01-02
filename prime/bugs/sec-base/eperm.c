/* chown() to another user, and chmod() of another user's file, fail with EACCES
   instead of EPERM. So "cp -p" of such a file prints an error and returns 1. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

int main (void)
{
#ifdef __CYGWIN__
  const char *foreign = "/cygdrive/c/Windows/win.ini";
  int other = 18;
#else
  const char *foreign = "/etc/passwd";
  int other = 0;
#endif
  char cmd[200];

  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("eperm.f", O_CREAT | O_RDWR, 0644));
  errno = 0;
  int r = chown ("eperm.f", other, -1);
  printf ("%s: chown (own file, other user) returned %d (%s), expected -1 (%s)\n", errno == EPERM ? "ok" : "BUG", r, strerror (errno), strerror (EPERM));
  errno = 0;
  r = chmod (foreign, 0666);
  printf ("%s: chmod (file of another user) returned %d (%s), expected -1 (%s)\n", errno == EPERM ? "ok" : "BUG", r, strerror (errno), strerror (EPERM));
  sprintf (cmd, "cp -p %s eperm.f", foreign);
  r = system (cmd);
  printf ("%s: %s: exit status %d, expected 0\n", r ? "BUG" : "ok", cmd, WEXITSTATUS (r));
  unlink ("eperm.f");
  return 0;
}
