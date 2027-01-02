/* Two descriptors of one master, from dup(), have to share the line that is being typed, and the packet mode */
#include "pt.h"
int main (void)
{
  char buf[100] = "", c = 1;
  int one = 1;
  start ();
  int d = dup (m);
  write (m, "abc", 3); write (d, "def\n", 4);
  int n = timed_read (s, buf, sizeof buf, 2000);
  char echo[100]; usleep (200000); read (m, echo, sizeof echo);
  ioctl (d, TIOCPKT, &one); write (s, "Z", 1); read (m, &c, 1);
  result (strcmp (buf, "abcdef\n") || c, "the slave reads \"%.*s\" (expected: \"abcdef\"), first byte in packet mode: %d (expected: 0)", n - 1, buf, c);
}
