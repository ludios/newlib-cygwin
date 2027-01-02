/* More than 101 back references that match the empty string.  */
#include "h.h"
int main (void)
{
  START;
  static char s[2001];
  for (int n = 100; n <= 1000; n += 100)
    {
      regex_t r;
      memset (s, 'a', n); s[n] = 0;
      regcomp (&r, "^( *)(\\1a)*$", E);
      int rc = regexec (&r, s, 0, NULL, 0);
      printf ("%s /^( *)(\\1a)*$/ on %d times 'a': %s, expected a match\n", rc ? "BUG" : "ok ", n, rc ? "no match" : "match");
      regfree (&r);
      if (n >= 300) break;
    }
}
