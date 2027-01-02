/* Some functions fail without setting errno. */
#include "ser.h"
int main ()
{
  struct termios t;
  start ();
  raw (tty, 1, 0);
  errno = 0;
  int n = tcflow (tty, 99), e = errno;
  printf ("%s: tcflow (fd, 99) = %d, errno %d (expected: -1, %d)\n", n < 0 && e == EINVAL ? "ok" : "BUG", n, e, EINVAL);
  tcgetattr (tty, &t);
  errno = 0;
  n = tcsetattr (tty, 99, &t), e = errno;
  printf ("%s: tcsetattr (fd, 99, &t) = %d, errno %d (expected: -1, %d)\n", n < 0 && e == EINVAL ? "ok" : "BUG", n, e, EINVAL);
#ifndef __linux__
  close (tty);
  tty = port ("/dev/ttyS1", O_RDONLY);
  errno = 0;
  n = tcdrain (tty), e = errno;
  printf ("%s: O_RDONLY: tcdrain (fd) = %d, errno %d (expected: 0)\n", n == 0 ? "ok" : "BUG", n, e);
#endif
  return 0;
}
