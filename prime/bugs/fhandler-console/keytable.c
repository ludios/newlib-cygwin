/* Keys that are pressed while a Windows program has turned off the input of
   escape sequences */
#include "con.h"
static void
check (const char *name, WORD key, DWORD state, const char *e1, const char *e2)
{
  char b[100] = {};
  DWORD mode;
  struct pollfd p = { 0, POLLIN };
  HANDLE h = CreateFileA ("CONIN$", GENERIC_READ | GENERIC_WRITE,
			  FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
			  OPEN_EXISTING, 0, NULL);
  poll (&p, 1, 0);	/* sets the mode */
  GetConsoleMode (h, &mode);
  SetConsoleMode (h, mode & ~0x200);
  press (0, key, state);
  SetConsoleMode (h, mode);
  CloseHandle (h);
  if (poll (&p, 1, 1000) > 0)
    (void) !read (0, b, 99);
  report ("%s: TERM=%s, %s gives ESC%s (expected: ESC%s)\n",
	  strcmp (b, e1) && strcmp (b, e2) ? "BUG" : "ok", getenv ("TERM"), name,
	  b + 1, e1 + 1);
}
static void
test (void)
{
  signal (SIGINT, SIG_IGN);
  set_raw (1, 0);
  check ("Up", VK_UP, ENHANCED_KEY, "\033[A", "\033OA");
  check ("Home", VK_HOME, ENHANCED_KEY, "\033[H", "\033OH");
  check ("F1", VK_F1, 0, "\033OP", "\033OP");
}
