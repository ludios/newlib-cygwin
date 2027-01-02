/* On a Samba share, getxattr() of any name returns the first attribute, and
   listxattr() only lists that one.  Argument: a directory there. */
#include "xa.h"
int main (int argc, char **argv)
{
  if (argc > 1 && chdir (argv[1])) { perror (argv[1]); return 1; }
  start ();
  char b[100] = "", list[100] = "";
  errno = 0; long e = getxattr ("f", "user.none", NULL, 0); int ee = errno;
  setxattr ("f", "user.one", "1", 1, 0); setxattr ("f", "user.two", "22", 2, 0);
  errno = 0; long n = getxattr ("f", "user.none", NULL, 0); int ne = errno;
  long t = getxattr ("f", "user.two", b, sizeof b - 1), l = listxattr ("f", list, sizeof list);
  errno = 0; int c = setxattr ("f", "user.new", "3", 1, XATTR_CREATE), ce = errno;
  printf ("%s: user.one=1 user.two=22: getxattr(\"user.two\") = %ld \"%s\", expected 2 \"22\"; listxattr() = %ld, expected 18; of a missing one: %ld (%s), without any attributes: %ld (%s), expected -1 (%s); XATTR_CREATE of a new one: %s, expected success\n",
	  t == 2 && l == 18 && n < 0 && e < 0 && !c ? "ok" : "BUG", t, b, l, n, err (n, ne), e, err (e, ee), strerror (ENODATA), err (c, ce));
}
