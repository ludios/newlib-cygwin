/* mbrtoc16() stores an uninitialized value if it has nothing to store */
#include <stdio.h>
#include <string.h>
#include <locale.h>
#include <uchar.h>
int main (void)
{
  mbstate_t st; char16_t c; int r, bad = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  memset (&st, 0, sizeof st); c = 0x5555; r = mbrtoc16 (&c, "\xe2\x82", 2, &st); bad |= c != 0x5555;
  printf ("%s: mbrtoc16 (&c, \"\\xe2\\x82\", 2, &st) = %d, c = %#x, expected -2, 0x5555\n", c == 0x5555 ? "ok" : "BUG", r, c);
  memset (&st, 0, sizeof st); c = 0x5555; r = mbrtoc16 (&c, NULL, 0, &st); bad |= c != 0x5555;
  printf ("%s: mbrtoc16 (&c, NULL, 0, &st) = %d, c = %#x, expected 0, 0x5555\n", c == 0x5555 ? "ok" : "BUG", r, c);
  return bad;
}
