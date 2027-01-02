/* In a legacy console, CUP to the column after the last one does nothing */
#include "legacy.h"
static void
test (void)
{
  char s[50];
  CONSOLE_SCREEN_BUFFER_INFO b;
  signal (SIGINT, SIG_IGN);
  GetConsoleScreenBufferInfo (screen (), &b);
  int last = b.srWindow.Right;
  sprintf (s, "\033[H\033[J\033[1;%dH", last + 2);
  out (s);
  int x = cursor ().X;
  report ("%s: CUP to the width + 1: column %d of 0..%d (expected: %d)\n",
	  x == last ? "ok" : "BUG", x, last, last);
  sprintf (s, "\033[1;%dH\t", last - 3);
  out (s);
  x = cursor ().X;
  report ("%s: TAB in column %d: column %d (expected: %d)\n",
	  x == last ? "ok" : "BUG", last - 4, x, last);
}
