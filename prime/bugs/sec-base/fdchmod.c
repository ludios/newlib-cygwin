/* As administrator: fchmod() and fchown() of an open file that belongs to
   another user fail, although chmod() and chown() of the same file work.
   Run with ADMIN=1. On Linux, run as root. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

int main (void)
{
  struct stat st;
  int other = 197108;		/* Administrator */

  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("fdchmod.d", 0700); chdir ("fdchmod.d"); unlink ("f");
  int fd = open ("f", O_CREAT | O_RDWR, 0600);
  /* What "cp -p" does as administrator with a file of another user. */
  if (fchown (fd, other, -1))
    return printf ("can't test: fchown (to another user): %s\n", strerror (errno)), 1;
  errno = 0;
  int r = fchmod (fd, 0640), e = errno;
  fstat (fd, &st);
  printf ("%s: fchmod (fd, 0640) returned %d (%s), mode is %o; expected 0 and 100640\n", r ? "BUG" : "ok", r, strerror (e), st.st_mode);
  errno = 0;
  r = fchown (fd, getuid (), -1); e = errno;
  printf ("%s: fchown (fd, back to us) returned %d (%s), expected 0\n", r ? "BUG" : "ok", r, strerror (e));
  errno = 0;
  r = chmod ("f", 0640); e = errno;
  printf ("for comparison, chmod () returned %d (%s)\n", r, strerror (e));
  close (fd); unlink ("f"); chdir (".."); rmdir ("fdchmod.d");
  return 0;
}
