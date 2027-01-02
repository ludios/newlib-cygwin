/* TIOCGWINSZ doesn't set ws_xpixel and ws_ypixel */
#include "con.h"
static void
test (void)
{
  struct winsize w;
  signal (SIGINT, SIG_IGN);
  memset (&w, 0x55, sizeof w);
  int n = ioctl (1, TIOCGWINSZ, &w);
  report ("%s: TIOCGWINSZ = %d: %d rows, %d columns, ws_xpixel %d, ws_ypixel %d "
	  "(expected: not the old values, 21845)\n",
	  w.ws_xpixel == 0x5555 ? "BUG" : "ok", n, w.ws_row, w.ws_col,
	  w.ws_xpixel, w.ws_ypixel);
}
