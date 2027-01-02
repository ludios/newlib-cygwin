/* A signal makes read() with VMIN > 1 lose the bytes that it has already */
#include "con.h"
static void handler (int s) { }
static void
test (void)
{
  char b[20];
  struct sigaction a = { .sa_handler = handler };
  signal (SIGINT, SIG_IGN);
  sigaction (SIGALRM, &a, NULL);
  set_raw (5, 0);
  type ("abc");
  ualarm (500000, 0);
  errno = 0;
  int n = read (0, b, 10), e = errno;
  type ("defgh");
  set_raw (1, 0);
  int m = read (0, b, 10);
  report ("%s: VMIN 5, 'abc', signal: read () = %d, %s; then 'defgh': read () "
	  "gives '%.*s' (expected: 3, then 'defgh')\n", n == 3 ? "ok" : "BUG", n,
	  n < 0 ? strerror (e) : "no error", m, b);
}
