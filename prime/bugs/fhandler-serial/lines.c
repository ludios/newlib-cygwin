/* tcsetattr() turns DTR and RTS on again. */
#include "ser.h"
int main ()
{
  struct termios t;
  start ();
  raw (tty, 1, 0);
  int off = TIOCM_DTR | TIOCM_RTS, before = -1, after = -1;
  ioctl (tty, TIOCMBIC, &off);
  ioctl (tty, TIOCMGET, &before);
  tcgetattr (tty, &t);
  cfsetispeed (&t, B9600); cfsetospeed (&t, B9600);
  tcsetattr (tty, TCSANOW, &t);
  ioctl (tty, TIOCMGET, &after);
  printf ("%s: TIOCMBIC: DTR %d RTS %d, then a new speed: DTR %d RTS %d (expected: still 0 0)\n", after & off ? "BUG" : "ok",
	  !!(before & TIOCM_DTR), !!(before & TIOCM_RTS), !!(after & TIOCM_DTR), !!(after & TIOCM_RTS));
  return 0;
}
