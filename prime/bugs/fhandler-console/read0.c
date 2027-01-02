/* read() of 0 bytes waits for input */
#include "con.h"
static void handler (int s) { }
static void
test (void)
{
  char b[20];
  struct sigaction a = { .sa_handler = handler };
  signal (SIGINT, SIG_IGN);
  sigaction (SIGALRM, &a, NULL);
  double start = now ();
  errno = 0;
  alarm (2);
  int n = read (0, b, 0), e = errno;
  report ("%s: read (0, b, 0) = %d, %s, after %.0f ms (expected: 0 at once)\n",
	  n ? "BUG" : "ok", n, n < 0 ? strerror (e) : "no error",
	  now () - start);
}
