/* A GB18030 character of 4 bytes (U+1F600) whose first 3 bytes are at the end
   of the stream's buffer: mbrtowc() returns 0, as for a null character, when it
   gets the last byte, and fgetwc() returns L'\0' and then skips a byte. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <wchar.h>
#include <errno.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!setlocale (LC_ALL, "zh_CN.GB18030")) { puts ("no locale"); return 2; }
  mbstate_t st; wchar_t w; int bad = 0;
  memset (&st, 0, sizeof st);
  size_t r1 = mbrtowc (&w, "\x94\x39\xfc", 3, &st), r2 = mbrtowc (&w, "\x36", 1, &st);
  printf ("%s: mbrtowc returned %d and %d, expected -2 and 1\n", r2 == 1 ? "ok" : "BUG", (int) r1, (int) r2);
  bad |= r2 != 1;
  for (int o = 65530; o < 65537; o++)
    {
      FILE *f = fopen ("/tmp/gbsplit.txt", "w");
      for (int i = 0; i < o; i++) putc ('a', f);
      fputs ("\x94\x39\xfc\x36" "xyz", f); fclose (f);
      f = fopen ("/tmp/gbsplit.txt", "r");
      wchar_t got[10]; int n = 0, i = 0; wint_t c;
      while ((c = fgetwc (f)) != WEOF) if (i++ >= o && n < 9) got[n++] = c;
      got[n] = 0;
      int ok = n == 5 && !wmemcmp (got, L"\xd83d\xde00xyz", 5);
      bad |= !ok;
      printf ("%s: at offset %d, fgetwc returned", ok ? "ok" : "BUG", o);
      for (i = 0; i < n; i++) printf (" %x", got[i]);
      printf (", expected d83d de00 78 79 7a\n");
      fclose (f);
    }
  remove ("/tmp/gbsplit.txt");
  return bad;
}
