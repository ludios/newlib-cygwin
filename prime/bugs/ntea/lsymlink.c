/* llistxattr() etc. open a symlink that is a reparse point without
   FILE_OPEN_REPARSE_POINT. */
#include "xa.h"
int main (void)
{
  start ();
  symlink ("f", "l");
  errno = 0; long n = llistxattr ("l", NULL, 0); int e = errno;
  errno = 0; long g = lgetxattr ("l", "user.a", NULL, 0); int ge = errno;
  printf ("%s: llistxattr() on a symlink: %ld (%s), expected 0; lgetxattr(): %ld (%s), expected -1 (%s)\n", n == 0 && g == -1 && ge == ENODATA ? "ok" : "BUG", n, err (n, e), g, err (g, ge), strerror (ENODATA));
}
