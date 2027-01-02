/* REG_NEWLINE: ^ after the last newline, in a regex with a back reference.  */
#include "h.h"
int main (void)
{
  START;
  static const char *re[] = { "^a\n^", "^(a)\\1\n^" }, *s[] = { "a\n", "aa\n" };
  for (int i = 0; i < 2; i++)
    {
      regex_t r;
      regcomp (&r, re[i], E | REG_NEWLINE);
      int rc = regexec (&r, s[i], 0, NULL, 0);
      printf ("%s %s: %s, expected a match\n", rc ? "BUG" : "ok ", i ? "/^(a)\\1\\n^/ on \"aa\\n\"" : "/^a\\n^/ on \"a\\n\"", rc ? "no match" : "match");
    }
}
