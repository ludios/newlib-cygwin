/* A line and then ^D, before the reader has read the line, e.g. pexpect's sendline() and sendeof() */
#include "pt.h"
int main (void)
{
  char buf[100];
  start ();
  write (m, "abc\n\004", 5);
  int a = timed_read (s, buf, sizeof buf, 3000), b = timed_read (s, buf, sizeof buf, 3000);
  result (b != 0, "1st read() of the slave: %d (expected: 4), 2nd: %s (expected: 0, the end of file)",
	  a, b == -2 ? "waits" : b == 0 ? "0" : "other");
}
