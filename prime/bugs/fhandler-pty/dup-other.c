/* The first descriptor of a master is closed after a dup(), then tcflush() of its slave acts on another terminal */
#include "pt.h"
int main (void)
{
  char buf[100] = "";
  int m2, s2;
  start ();
  int d = dup (m);
  close (m);
  openpty (&m2, &s2, NULL, NULL, NULL);
  write (m2, "abc", 3); usleep (100000);
  tcflush (s, TCIFLUSH);		/* of the first terminal */
  write (m2, "def\n", 4);
  int n = timed_read (s2, buf, sizeof buf, 2000);
  result (strcmp (buf, "abcdef\n"), "the 2nd terminal reads \"%.*s\" (expected: \"abcdef\")", n - 1, buf);
}
