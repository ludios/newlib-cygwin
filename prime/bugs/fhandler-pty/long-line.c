/* A line of 1001 bytes, and a read() with room for 4096 */
#include "pt.h"
int main (void)
{
  char buf[4096];
  start ();
  memset (buf, 'x', 1000); buf[1000] = '\n';
  write (m, buf, 1001); usleep (200000);
  int n = timed_read (s, buf, sizeof buf, 2000);
  result (n != 1001, "read() of a line of 1001 bytes: %d (expected: 1001)", n);
}
