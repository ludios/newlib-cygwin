/* write() of 64 KiB or more loses a character */
#include "con.h"
static void
test (void)
{
  static char text[65540];
  signal (SIGINT, SIG_IGN);
  for (int i = 0; i < 65540; i++)
    text[i] = i % 100 == 99 ? '\n' : '0' + i % 10;
  out ("\033[H\033[J");
  ssize_t n = write (1, text, 65540);
  char *s = line (cursor ().Y);
  report ("%s: write () = %zd, the last line is '%s' (expected: '%.40s')\n",
	  strlen (s) == 40 ? "ok" : "BUG", n, s, text + 65500);
}
