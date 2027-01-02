/* read() of a slave after its master was closed */
#include "pt.h"
int main (void)
{
  char c;
  start ();
  close (m);
  int n = read (s, &c, 1);
  result (n != 0, "read() after the hangup: %d, %s (expected: 0)", n, n ? strerror (errno) : "no error");
}
