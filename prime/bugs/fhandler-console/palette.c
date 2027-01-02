/* After any CSI ? sequence, OSC 4 etc. no longer set a color */
#include "con.h"
static unsigned
color (void)	/* ANSI color 1 is Windows color 4. */
{
  CONSOLE_SCREEN_BUFFER_INFOEX b = { .cbSize = sizeof b };
  HANDLE h = screen ();
  GetConsoleScreenBufferInfoEx (h, &b);
  CloseHandle (h);
  return b.ColorTable[4];
}
static void
check (const char *what, const char *before, const char *set, unsigned expected)
{
  out (before);
  out (set);
  unsigned c = color ();
  report ("%s: after %s, OSC 4 gives color 1 the BGR value %06x (expected: "
	  "%06x)\n", c == expected ? "ok" : "BUG", what, c, expected);
}
static void
test (void)
{
  signal (SIGINT, SIG_IGN);
  check ("CSI m", "\033[m", "\033]4;1;rgb:11/22/33\007", 0x332211);
  check ("CSI ? 25 h", "\033[?25h", "\033]4;1;rgb:44/55/66\007", 0x665544);
  check ("OSC 4 ; 1 ; ?", "\033[m\033]4;1;?\007", "\033]4;1;rgb:77/88/99\007",
	 0x998877);
}
