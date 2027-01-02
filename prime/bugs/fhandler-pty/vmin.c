/* read() with VMIN = 0, when there is no input */
#include "pt.h"
int main (void)
{
  char buf[100];
  start ();
  raw (0, 3, 0); int a = timed_read (s, buf, sizeof buf, 3000), e = errno;
  raw (0, 0, 0); int b = timed_read (s, buf, sizeof buf, 3000);
  result (a || b, "read() with VMIN=0, VTIME=3: %d, %s; with VMIN=0, VTIME=0: %d (expected: 0 and 0)", a, a ? strerror (e) : "no error", b);
}
