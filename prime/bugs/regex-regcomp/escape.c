/* regcomp() of a basic regex rejects many non-ASCII letters.  */
#include "re.h"
int main (void)
{
  START;
  check (U, "č", 0, "č", 0, 2);
  check (U, "ą", 0, "ą", 0, 2);
  check (U, "Привет", 0, "Привет", 0, 12);
  check (U, "ελληνικά", 0, "ελληνικά", 0, 16);
  check ("en_US.ISO-8859-1", "\xe9", 0, "\xe9", 0, 1);
  setlocale (LC_ALL, U);
  int rejected = 0, n = 0;
  for (int c = 0x80; c < 0x10000; c++)
    {
      char s[4] = { 0xc0 | c >> 6, 0x80 | c & 63 }; regex_t r;
      if (c >= 0xd800 && c < 0xe000) continue;
      if (c >= 0x800) s[0] = 0xe0 | c >> 12, s[1] = 0x80 | c >> 6 & 63, s[2] = 0x80 | c & 63;
      n++;
      if (regcomp (&r, s, 0)) rejected++; else regfree (&r);
    }
  printf ("%s %d of the %d characters from U+0080 to U+FFFF are rejected, expected 0\n", rejected ? "BUG" : "ok ", rejected, n);
}
