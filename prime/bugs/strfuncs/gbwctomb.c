/* GB18030: after a lone high surrogate, wctomb() fails forever */
#include <stdio.h>
#include <stdlib.h>
#include <locale.h>
int main (void)
{
  char b[16]; int r, bad = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!setlocale (LC_ALL, "zh_CN.GB18030")) { puts ("no locale"); return 2; }
  wctomb (b, 0xd83d); wctomb (b, L'a'); wctomb (NULL, 0);
  for (int i = 0; i < 3; i++) { r = wctomb (b, L'a'); bad |= r != 1; printf ("%s: wctomb (b, L'a') = %d, expected 1\n", r == 1 ? "ok" : "BUG", r); }
  return bad;
}
