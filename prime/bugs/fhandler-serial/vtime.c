/* With VMIN 1 and VTIME 5, read() doesn't return when there is a byte. */
#include "ser.h"
int main ()
{
  char buf[100];
  start ();
  raw (tty, 1, 5);
  pid_t pid = fork ();
  if (!pid)
    {
      for (int i = 0; i < 20; i++)
	{ write (peer, "x", 1); usleep (200000); }
      _exit (0);
    }
  double s = now ();
  int n = read (tty, buf, 100), e = errno;
  double d = now () - s;
  printf ("%s: VMIN 1, VTIME 5, 1 byte arrives each 0.2 s: read(100) = %s after %.1f s (expected: 1 at once)\n",
	  n < 5 ? "ok" : "BUG", result (n, e), d);
  waitpid (pid, NULL, 0);
  return 0;
}
