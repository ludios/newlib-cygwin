/* With IGNCR, read() waits for another byte after '\r', and keeps a '\r'
   without '\n'. If it is nonblocking, it invents a byte. */
#include "ser.h"
static void show (const char *what, int n, int e, const char *buf, int ok, const char *expected)
{
  printf ("%s: %s: read() = %s:", ok ? "ok" : "BUG", what, result (n, e));
  for (int i = 0; i < n; i++)
    printf (" %02x", (unsigned char) buf[i]);
  printf (" (expected: %s)\n", expected);
}
int main ()
{
  char buf[100];
  struct termios t;
  start ();
  raw (tty, 1, 0);
  tcgetattr (tty, &t);
  t.c_iflag = IGNCR;
  tcsetattr (tty, TCSANOW, &t);
  write (peer, "ab\r", 3);
  usleep (300000);
  pid_t pid = send_later (2, "\r\n");
  double s = now ();
  int n = read (tty, buf, 100), e = errno;
  double d = now () - s;
  printf ("%s: IGNCR, \"ab\\r\" is there: read() returned after %.1f s (expected: at once)\n", d < 1 ? "ok" : "BUG", d);
  waitpid (pid, NULL, 0);
  show ("IGNCR, \"ab\\r\"", n, e, buf, n == 2, "61 62");
  usleep (200000);
  fcntl (tty, F_SETFL, O_RDWR | O_NONBLOCK);
  while (read (tty, buf, 100) > 0)
    ;
  write (peer, "ab\r", 3);
  usleep (300000);
  n = read (tty, buf, 100), e = errno;
  show ("O_NONBLOCK, \"ab\\r\"", n, e, buf, n == 2, "61 62");
  n = read (tty, buf, 100), e = errno;
  show ("read again", n, e, buf, n < 0 && e == EAGAIN, "-1, EAGAIN");
  return 0;
}
