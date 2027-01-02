/* c32rtomb() and c16rtomb() accept lone surrogates */
#include <stdio.h>
#include <string.h>
#include <locale.h>
#include <uchar.h>
static int bad;
static void t (const char *what, long got, long want) { bad |= got != want; printf ("%s: %s = %ld, expected %ld\n", got == want ? "ok" : "BUG", what, got, want); }
int main (void)
{
  mbstate_t st; char b[16]; char32_t c;
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  memset (&st, 0, sizeof st); t ("c32rtomb (b, 0xd800, &st)", c32rtomb (b, 0xd800, &st), -1);
  memset (&st, 0, sizeof st); t ("c32rtomb (b, 0xdc00, &st)", c32rtomb (b, 0xdc00, &st), -1);
  memset (&st, 0, sizeof st); c16rtomb (b, 0xd800, &st); t ("c16rtomb (b, 'a', &st) after 0xd800", c16rtomb (b, 'a', &st), -1);
  memset (&st, 0, sizeof st); t ("mbrtoc32 (&c, \"\\xed\\xb0\\x80\", 3, &st)", mbrtoc32 (&c, "\xed\xb0\x80", 3, &st), -1);
  return bad;
}
