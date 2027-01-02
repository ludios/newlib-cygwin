/* Two descriptors of one master, from dup(), have to share the packet mode */
#include "pt.h"
int main (void)
{
  char c = 1;
  int one = 1;
  start ();
  int d = dup (m);
  ioctl (d, TIOCPKT, &one); write (s, "Z", 1); read (m, &c, 1);
  result (c, "the first byte in packet mode is %d (expected: 0)", c);
}
