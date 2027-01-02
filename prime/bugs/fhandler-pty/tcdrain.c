/* tcdrain() while there is input that nobody has read yet */
#include "pt.h"
int main (void)
{
  start ();
  write (m, "typed\n", 6); usleep (200000);
  char buf[100]; read (m, buf, sizeof buf);	/* the echo, so no output is left */
  pid_t pid = fork ();
  if (pid == 0) { tcdrain (s); _exit (0); }
  int st = wait_ms (pid, 5000);
  result (st == -1, "tcdrain() of a slave with type-ahead %s (expected: returns)", st == -1 ? "hangs" : "returns");
  _exit (0);
}
