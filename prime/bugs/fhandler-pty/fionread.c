/* FIONREAD with several writes waiting, and on the master with an echo waiting */
#include "pt.h"
int main (void)
{
  int canon, raws, echo;
  start ();
  write (m, "abc\n", 4); write (m, "defg\n", 5); usleep (200000);
  ioctl (s, FIONREAD, &canon);
  ioctl (m, FIONREAD, &echo);
  tcflush (s, TCIFLUSH);
  raw (1, 0, 0);
  write (m, "a", 1); write (m, "b", 1); write (m, "c", 1); usleep (200000);
  ioctl (s, FIONREAD, &raws);
  result (canon != 9 || raws != 3 || echo != 11, "FIONREAD, slave: %d for 2 lines (expected: 9), %d for 3 keys in raw mode (expected: 3); master with an echo: %d (expected: 11)", canon, raws, echo);
}
