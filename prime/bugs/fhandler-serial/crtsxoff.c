/* Turning CRTSCTS off leaves RTS flow control (CRTSXOFF) on. */
#include "ser.h"
int main ()
{
  struct termios t;
  start ();
  raw (tty, 1, 0);
  tcgetattr (tty, &t);
  unsigned before = t.c_cflag;
  t.c_cflag |= CRTSCTS;
  tcsetattr (tty, TCSANOW, &t);
  tcgetattr (tty, &t);
  t.c_cflag &= ~CRTSCTS;
  tcsetattr (tty, TCSANOW, &t);
  tcgetattr (tty, &t);
  printf ("%s: c_cflag is %x, after CRTSCTS was on and off again: %x (expected: the same)\n", t.c_cflag == before ? "ok" : "BUG", before, t.c_cflag);
  return 0;
}
