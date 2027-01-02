/* read() from a raw console with VMIN 0 or VTIME > 0, without input */
#include "con.h"
static void handler (int s) { }
static void
check (int vmin, int vtime, int expected, const char *expected_text)
{
  char b[20];
  set_raw (vmin, vtime);
  double start = now ();
  errno = 0;
  alarm (3);
  int n = read (0, b, 10), e = errno;
  alarm (0);
  int ms = now () - start;
  report ("%s: VMIN %d, VTIME %d: read () = %d, %s after %d ms (expected: %s)\n",
	  n == (expected == 3000 ? -1 : 0) && ms > expected - 100
	  ? "ok" : "BUG", vmin, vtime, n, n < 0 ? strerror (e) : "no error", ms,
	  expected_text);
}
static void
test (void)
{
  struct sigaction a = { .sa_handler = handler };
  signal (SIGINT, SIG_IGN);
  sigaction (SIGALRM, &a, NULL);
  check (0, 0, 0, "0 at once");
  check (0, 10, 1000, "0 after 1000 ms");
  check (1, 10, 3000, "still waits when a signal comes after 3000 ms");
}
