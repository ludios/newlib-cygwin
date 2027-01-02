/* ESC 8 doesn't restore the colors, and not the right row after scrolling */
#include "con.h"
static WORD
attribute (int x, int y)
{
  WORD a = 0;
  DWORD n;
  HANDLE h = screen ();
  ReadConsoleOutputAttribute (h, &a, 1, (COORD) { x, y }, &n);
  CloseHandle (h);
  return a;
}
static void
native (const char *s)	/* without Cygwin */
{
  DWORD n;
  HANDLE h = screen ();
  WriteConsoleA (h, s, strlen (s), &n, NULL);
  CloseHandle (h);
}
static int
color (void (*o) (const char *))
{
  o ("\033c\033[H\033[J\033[0m\0337\033[31m\0338X");
  COORD c = cursor ();
  return attribute (c.X - 1, c.Y);
}
static int
row (void (*o) (const char *))
{
  CONSOLE_SCREEN_BUFFER_INFO b;
  o ("\033[0m\033[99;5H\0337\r\n\n\n\n\0338Y");
  HANDLE h = screen ();
  GetConsoleScreenBufferInfo (h, &b);
  CloseHandle (h);
  return b.dwCursorPosition.Y - b.srWindow.Top + 1;
}
static void
test (void)
{
  signal (SIGINT, SIG_IGN);
  int c = color (out), r = row (out);
  out ("\033c");
  int nc = color (native), nr = row (native);
  report ("%s: ESC 7, CSI 31 m, ESC 8, X: X has the attributes %#x (expected, as"
	  " without Cygwin: %#x)\n", c == nc ? "ok" : "BUG", c, nc);
  report ("%s: ESC 7 in the last row, 4 new lines, ESC 8: in row %d of the "
	  "window (expected, as without Cygwin: %d)\n", r == nr ? "ok" : "BUG",
	  r, nr);
}
