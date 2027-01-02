/* In a legacy console, a long title of the window appears on the screen */
#include "legacy.h"
static void
test (void)
{
  char s[400] = "\033]0;";
  signal (SIGINT, SIG_IGN);
  out ("\033[H\033[J");
  int y = cursor ().Y, n = strlen (s);
  memset (s + n, 't', 300);
  strcpy (s + n + 300, "\007");
  /* As in a real legacy console, without escape sequences */
  SetConsoleMode (screen (), 3);
  out (s);
  report ("%s: after setting a title of 300 characters, the screen shows "
	  "'%.20s' (expected: '')\n", line (y)[0] ? "BUG" : "ok", line (y));
}
