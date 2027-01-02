/* listxattr() returns an incomplete list if the buffer is too small. */
#include "xa.h"
int main (void)
{
  start ();
  setxattr ("f", "user.one", "1", 1, 0); setxattr ("f", "user.two", "1", 1, 0);
  char b[100];
  errno = 0; long r5 = listxattr ("f", b, 5); int e5 = errno;
  errno = 0; long r12 = listxattr ("f", b, 12); int e12 = errno;
  printf ("%s: 2 attributes, 18 bytes: listxattr() with 5 bytes = %ld, with 12 bytes = %ld (errno: %s), expected -1 (%s)\n", r5 == -1 && e5 == ERANGE && r12 == -1 && e12 == ERANGE ? "ok" : "BUG", r5, r12, strerror (e12), strerror (ERANGE));
}
