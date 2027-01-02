/* A signal doesn't interrupt read() on a serial port; with VTIME, read()
   returns 0 then, and loses what has arrived. */
#include "ser.h"
int main ()
{
  char buf[10];
  start ();
  raw (tty, 1, 0);
  pid_t pid = send_later (4, "x");
  double t = now ();
  alarm (1);
  int n = read (tty, buf, 10), e = errno;
  printf ("%s: VMIN 1, VTIME 0, SIGALRM after 1 s: read() = %s after %.1f s (expected: -1, EINTR after 1 s)\n",
	  n < 0 && e == EINTR ? "ok" : "BUG", result (n, e), now () - t);
  waitpid (pid, NULL, 0);
  raw (tty, 5, 20);
  pid = send_later (0.5, "abc");
  alarm (1);
  n = read (tty, buf, 10), e = errno;
  waitpid (pid, NULL, 0);
  int left = 0;
  ioctl (tty, TIOCINQ, &left);
  printf ("%s: VMIN 5, VTIME 20, \"abc\", then SIGALRM: read() = %s, %d bytes left (expected: 3)\n",
	  n == 3 ? "ok" : "BUG", result (n, e), left);
  return 0;
}
