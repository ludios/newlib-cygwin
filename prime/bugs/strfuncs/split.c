/* mbrtoc32() and mbrtoc16() if a buffer ends after the third byte of four, and
   mbrtoc32() after an invalid fourth byte */
#include <stdio.h>
#include <string.h>
#include <locale.h>
#include <uchar.h>
static int bad;
static void t (const char *what, long got, unsigned c, long want, unsigned wantc)
{
  int ok = got == want && (want <= 0 || c == wantc); bad |= !ok;
  printf ("%s: %s = %ld, c = %#x, expected %ld", ok ? "ok" : "BUG", what, got, c, want);
  printf (want > 0 ? ", %#x\n" : "\n", wantc);
}
int main (void)
{
  mbstate_t st; long r, s; char32_t c; char16_t u;
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  memset (&st, 0, sizeof st);
  r = mbrtoc32 (&c, "\xF0\x9F\x98", 3, &st); t ("mbrtoc32 (&c, \"\\xf0\\x9f\\x98\", 3, &st)", r, c, -2, 0);
  r = mbrtoc32 (&c, "\x80", 1, &st); t ("mbrtoc32 (&c, \"\\x80\", 1, &st)", r, c, 1, 0x1f600);
  memset (&st, 0, sizeof st);
  r = mbrtoc16 (&u, "\xF0\x9F\x98", 3, &st); t ("mbrtoc16 (&c, \"\\xf0\\x9f\\x98\", 3, &st)", r, u, -2, 0);
  r = mbrtoc16 (&u, "\x80", 1, &st); t ("mbrtoc16 (&c, \"\\x80\", 1, &st)", r, u, 1, 0xd83d);
  memset (&st, 0, sizeof st);
  s = mbrtoc32 (&c, "\xF0\x9F\x98\x80", 4, &st);
  r = mbrtoc32 (&c, "\xF0\x9F\x98" "x", 4, &st);
  t ("mbrtoc32 (&c, \"\\xf0\\x9f\\x98x\", 4, &st) after a valid character", r, c, -1, 0);
  return bad;
}
