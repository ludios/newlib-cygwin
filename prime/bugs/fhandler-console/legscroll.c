/* In a legacy console, CSI 1 T clears the window, if something is above it */
#include "legacy.h"
static void
test (void)
{
  char s[50];
  CONSOLE_SCREEN_BUFFER_INFO b;
  signal (SIGINT, SIG_IGN);
  out ("\033c");
  for (int n = 1; n <= 40; n++)
    {
      sprintf (s, "line %d\r\n", n);
      out (s);
    }
  GetConsoleScreenBufferInfo (screen (), &b);
  int top = b.srWindow.Top;
  char *before = line (top);
  out ("\033[1T");
  char *after = line (top + 1);
  report ("%s: window at line %d, CSI 1 T: the second row has '%s' (expected: "
	  "'%s')\n", strcmp (before, after) ? "BUG" : "ok", top, after, before);
}
