/* tcsetattr (..., TCSAFLUSH, ...) doesn't discard the input */
#include "con.h"
#include <pty.h>
static void
check (const char *name, int fd)
{
  char b[100];
  struct termios t;
  tcgetattr (fd, &t);
  cfmakeraw (&t);
  t.c_cc[VMIN] = 1;
  tcsetattr (fd, TCSAFLUSH, &t);
  fcntl (fd, F_SETFL, O_NONBLOCK);
  int n = read (fd, b, 100);
  report ("%s: %s: read () = %d after TCSAFLUSH (expected: -1)\n",
	  n == -1 ? "ok" : "BUG", name, n);
}
static void
test (void)
{
  int m, s;
  signal (SIGINT, SIG_IGN);
  type ("typeahead\r");
  usleep (300000);
  check ("console", 0);
  openpty (&m, &s, NULL, NULL, NULL);
  write (m, "typeahead\n", 10);
  usleep (300000);
  check ("pty", s);
}
