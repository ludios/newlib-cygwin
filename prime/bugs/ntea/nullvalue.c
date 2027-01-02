/* setxattr (path, name, NULL, 8, 0) stores 8 bytes of the stack. */
#include "xa.h"
int main (void)
{
  start ();
  setxattr ("f", "user.a", "12345678", 8, 0);
  char o[1000]; memset (o, 'S', sizeof o); setxattr ("f", "user.b", o, sizeof o, 0);	/* something else on the stack */
  errno = 0; int r = setxattr ("f", "user.a", NULL, 8, 0), e = errno;
  unsigned char b[8]; getxattr ("f", "user.a", b, 8);
  printf ("%s: setxattr() with the value NULL and the size 8: %s, expected %s; the attribute is now", r == 0 ? "BUG" : "ok", err (r, e), strerror (EFAULT));
  for (int i = 0; i < 8; i++) printf (" %02x", b[i]); puts (", expected 31 32 33 34 35 36 37 38");
}
