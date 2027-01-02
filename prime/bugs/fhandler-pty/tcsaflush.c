/* tcsetattr (TCSAFLUSH) has to throw away the input that nobody has read yet */
#include "pt.h"
int main (void)
{
  char buf[100];
  struct termios t;
  start ();
  tcgetattr (s, &t);
  write (m, "abc\n", 4); usleep (200000);
  tcsetattr (s, TCSAFLUSH, &t);
  int n = timed_read (s, buf, sizeof buf, 1000);
  result (n != -2, "read() after TCSAFLUSH %s (expected: waits)", n == -2 ? "waits" : "returns the old input");
}
