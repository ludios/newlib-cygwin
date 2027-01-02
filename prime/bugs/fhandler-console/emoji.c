/* A UTF-8 character of 4 bytes that is split between two write() calls, or
   typed in canonical mode */
#include "con.h"
static void
check (const char *what, const char *expected)
{
  char *s = line (0);
  report ("%s: %s: screen shows '%s' (expected: '%s')\n",
	  strcmp (s, expected) ? "BUG" : "ok", what, s, expected);
  out ("\033[H\033[J");
}
static void
test (void)
{
  char whole[1000], b[100];
  signal (SIGINT, SIG_IGN);
  out ("\033[H\033[J");
  write (1, "\xf0\x9f\x98\x80|", 5);	/* The API has U+FFFD for emoji. */
  strcpy (whole, line (0));
  check ("one write ()", whole);
  for (int i = 1; i < 4; i++)
    {
      sprintf (b, "split after %d bytes", i);
      write (1, "\xf0\x9f\x98\x80|", i);
      write (1, "\xf0\x9f\x98\x80|" + i, 5 - i);
      check (b, whole);
    }
  press (0xd83d, 0, 0);
  press (0xde00, 0, 0);
  type ("|\r");
  read (0, b, 100);
  check ("echo of a typed one", whole);
  write (1, "\xf0\x9f\x98" "A|", 5);	/* not terminated, then an A */
  char *s = line (0);
  report ("%s: f0 9f 98 'A' '|': screen shows '%s' (expected: with an A)\n",
	  strchr (s, 'A') ? "ok" : "BUG", s);
}
