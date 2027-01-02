/* XATTR_CREATE overwrites an attribute if the file can't be read, and
   XATTR_REPLACE and removexattr() need the right to read it. */
#include "xa.h"
int main (void)
{
  start ();
  setxattr ("f", "user.a", "old", 3, 0); setxattr ("f", "user.b", "old", 3, 0);
  chmod ("f", 0200);
  errno = 0; int c = setxattr ("f", "user.a", "new", 3, XATTR_CREATE), ce = errno;
  errno = 0; int r = removexattr ("f", "user.b"), re = errno;
  chmod ("f", 0600);
  char b[4] = ""; getxattr ("f", "user.a", b, 3);
  printf ("%s: mode 0200: XATTR_CREATE of an existing attribute: %s, its value is now \"%s\", expected %s and \"old\"; removexattr(): %s, expected success\n", c == 0 || r ? "BUG" : "ok", err (c, ce), b, strerror (EEXIST), err (r, re));
}
