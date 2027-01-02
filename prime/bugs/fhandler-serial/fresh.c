/* read() on a port that was just opened waits until the buffer is full, and
   after a tcsetattr() that only sets the speed, it returns 0 at once. */
#include "ser.h"
int main ()
{
  char buf[100];
  struct termios t;
  start ();
  reopen ();
  tcgetattr (tty, &t);
  printf ("VMIN %d VTIME %d ICANON %d\n", t.c_cc[VMIN], t.c_cc[VTIME], !!(t.c_lflag & ICANON));
  pid_t a = send_later (0.5, "hello\n"), b = send_later (4, "0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890\n");
  double s = now ();
  int n = read (tty, buf, 100), e = errno;
  double d = now () - s;
  printf ("%s: \"hello\\n\" arrives after 0.5 s: read(100) = %s after %.1f s (expected: 1 to 6 after 0.5 s)\n",
	  d < 3 && n > 0 && n < 7 ? "ok" : "BUG", result (n, e), d);
  waitpid (a, NULL, 0); waitpid (b, NULL, 0);
  usleep (300000);
  tcflush (tty, TCIFLUSH);
  reopen ();
  tcgetattr (tty, &t);
  cfsetispeed (&t, B9600); cfsetospeed (&t, B9600);
  tcsetattr (tty, TCSANOW, &t);
  tcgetattr (peer, &t);
  cfsetispeed (&t, B9600); cfsetospeed (&t, B9600);
  tcsetattr (peer, TCSANOW, &t);
  a = send_later (0.5, "hello\n");
  s = now ();
  n = read (tty, buf, 100), e = errno;
  printf ("%s: same after tcgetattr(), cfsetspeed(), tcsetattr(): read(100) = %s after %.1f s (expected: 1 to 6 after 0.5 s)\n",
	  n > 0 && n < 7 ? "ok" : "BUG", result (n, e), now () - s);
  waitpid (a, NULL, 0);
  return 0;
}
