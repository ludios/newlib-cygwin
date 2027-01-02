/* Keys that are pressed directly after Ctrl+C get lost */
#include "con.h"
static void handler (int s) { }
static void
test (void)
{
  char b[100];
  struct pollfd p = { 0, POLLIN };
  struct sigaction a = { .sa_handler = handler };
  sigaction (SIGINT, &a, NULL);
  type ("abc\003def\r");
  usleep (500000);
  int n = poll (&p, 1, 1000) > 0 ? read (0, b, 100) : 0;
  report ("%s: 'abc', Ctrl+C, 'def', Enter: read () gives %d bytes (expected, as"
	  " in a pty: 4, 'def')\n", n == 4 ? "ok" : "BUG", n);
}
