/* ONLCR changes the output although OPOST is off. */
#include "ser.h"
int main ()
{
  char buf[100];
  struct termios t;
  start ();
  raw (tty, 1, 0);
  tcgetattr (tty, &t);
  t.c_oflag = ONLCR;
  tcsetattr (tty, TCSANOW, &t);
  write (tty, "a\nb", 3);
  usleep (300000);
  int n = 0;
  ioctl (peer, TIOCINQ, &n);
  n = read (peer, buf, sizeof buf);
  printf ("%s: ONLCR without OPOST, write(\"a\\nb\"): the other side got %d bytes:", n == 3 ? "ok" : "BUG", n);
  for (int i = 0; i < n; i++)
    printf (" %02x", buf[i]);
  puts (" (expected: 61 0a 62)");
  return 0;
}
