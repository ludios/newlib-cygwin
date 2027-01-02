/* Of 2048 waiting input records, the last is half of an emoji: it gets lost */
#include "con.h"
static void
test (void)
{
  static INPUT_RECORD r[2049];
  static char b[20000];
  DWORD k;
  int n, total = 0;
  struct pollfd p = { 0, POLLIN };
  signal (SIGINT, SIG_IGN);
  set_raw (1, 0);
  for (int i = 0; i < 2049; i++)
    {
      r[i].EventType = KEY_EVENT;
      r[i].Event.KeyEvent.bKeyDown = 1;
      r[i].Event.KeyEvent.wRepeatCount = 1;
      r[i].Event.KeyEvent.uChar.UnicodeChar
	= i < 2047 ? 'a' : i == 2047 ? 0xd83d : 0xde00;
    }
  HANDLE h = CreateFileA ("CONIN$", GENERIC_READ | GENERIC_WRITE,
			  FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
			  OPEN_EXISTING, 0, NULL);
  WriteConsoleInputW (h, r, 2049, &k);
  do
    total += read (0, b + total, sizeof b - total);
  while (poll (&p, 1, 500) > 0);
  n = strspn (b, "a");
  report ("%s: 2047 a and an emoji: %d a, then", strcmp (b + n, "😀") ? "BUG" : "ok",
	  n);
  for (int i = n; i < total; i++)
    report (" %02x", b[i] & 255);
  report (" (expected: 2047 a, then f0 9f 98 80)\n");
}
