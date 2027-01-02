/* ^D, and a reader that uses O_NONBLOCK */
#include "pt.h"
int main (void)
{
  char buf[100];
  start ();
  fcntl (s, F_SETFL, O_RDWR | O_NONBLOCK);
  write (m, "\004", 1); usleep (200000);
  int a = read (s, buf, sizeof buf), b = read (s, buf, sizeof buf), c = read (s, buf, sizeof buf);
  struct pollfd p = { s, POLLIN };
  int ready = poll (&p, 1, 0);
  fcntl (s, F_SETFL, O_RDWR);
  int d = timed_read (s, buf, sizeof buf, 1000);
  result (b == 0 || ready || d != -2, "read() after one ^D: %d %d %d (expected: 0 -1 -1), poll(): %d (expected: 0), then a blocking read() %s (expected: waits)",
	  a, b, c, ready, d == -2 ? "waits" : "returns 0");
}
