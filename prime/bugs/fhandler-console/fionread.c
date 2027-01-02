/* FIONREAD doesn't count what poll() or read() has taken from the console */
#include "con.h"
static void
test (void)
{
  char b[100];
  int n;
  struct pollfd p = { 0, POLLIN };
  signal (SIGINT, SIG_IGN);
  type ("hello\r");
  poll (&p, 1, 1000);
  ioctl (0, FIONREAD, &n);
  report ("%s: FIONREAD after poll (): %d (expected: 6)\n",
	  n == 6 ? "ok" : "BUG", n);
  (void) !read (0, b, 1);
  ioctl (0, FIONREAD, &n);
  ssize_t r = read (0, b, 100);
  report ("%s: FIONREAD after reading 1 byte: %d, but read () = %zd (expected:"
	  " 5)\n", n == 5 ? "ok" : "BUG", n, r);
}
