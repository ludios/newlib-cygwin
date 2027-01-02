/* tcflush() while the input is stopped with tcflow (TCIOFF) */
#include "pt.h"
int main (void)
{
  start ();
  write (m, "typed\n", 6); usleep (100000);
  pid_t pid = fork ();
  if (pid == 0) { tcflow (s, TCIOFF); tcflush (s, TCIFLUSH); _exit (0); }
  int st = wait_ms (pid, 3000);
  result (st == -1, "tcflush() after tcflow (TCIOFF) %s (expected: returns)", st == -1 ? "hangs" : "returns");
  _exit (0);
}
