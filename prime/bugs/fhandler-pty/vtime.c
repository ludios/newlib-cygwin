/* read() with VMIN = 1 and VTIME = 3 has to wait for the first byte without a limit */
#include "pt.h"
int main (void)
{
  char buf[100];
  start ();
  raw (1, 3, 0);
  double t = now ();
  int n = timed_read (s, buf, sizeof buf, 2000), e = errno;
  result (n != -2, "read() without input: %s after %.0f ms (expected: waits until the signal after 2000 ms)", n == -2 ? "waits" : strerror (e), now () - t);
}
