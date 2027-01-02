/* CS5 | CSTOPB is refused. */
#include "ser.h"
int main ()
{
  struct termios t;
  start ();
  raw (tty, 1, 0);
  tcgetattr (tty, &t);
  t.c_cflag = (t.c_cflag & ~CSIZE) | CS5 | CSTOPB;
  int n = tcsetattr (tty, TCSANOW, &t), e = errno;
  printf ("%s: tcsetattr() with CS5 | CSTOPB = %s (expected: 0, with 1.5 stop bits)\n", n ? "BUG" : "ok", result (n, e));
  return 0;
}
