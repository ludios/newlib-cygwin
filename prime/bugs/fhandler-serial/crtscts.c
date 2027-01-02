/* TIOCMSET turns CRTSCTS off. */
#include "ser.h"
int main ()
{
  struct termios t;
  start ();
  raw (tty, 1, 0);
  tcgetattr (tty, &t);
  t.c_cflag |= CRTSCTS;
  tcsetattr (tty, TCSANOW, &t);
  tcgetattr (tty, &t);
  int before = !!(t.c_cflag & CRTSCTS), lines;
  ioctl (tty, TIOCMGET, &lines);
  ioctl (tty, TIOCMSET, &lines);
  tcgetattr (tty, &t);
  int after = !!(t.c_cflag & CRTSCTS);
  printf ("%s: CRTSCTS is %d, after TIOCMGET and TIOCMSET with the same lines: %d (expected: 1)\n", before && !after ? "BUG" : "ok", before, after);
  return 0;
}
