/* backref() calls itself for each character that a * matches.  */
#include "h.h"
int main (void)
{
  START;
  static char s[200001];
  for (int n = 2000; n <= 200000; n *= 10)
    {
      int st; pid_t pid = fork ();
      if (pid == 0)
	{
	  regex_t r; regmatch_t m[1];
	  memset (s, 'x', n); s[0] = s[n - 1] = '"';
	  regcomp (&r, "^(['\"]).*\\1$", E);
	  _exit (regexec (&r, s, 1, m, 0) == 0 && m[0].rm_eo == n ? 0 : 1);
	}
      const char *what = wait_for (pid);
      printf ("%s /^(['\"]).*\\1$/ on a quoted string of %d characters: %s, expected a match\n", what ? "BUG" : "ok ", n, what ?: "match");
    }
}
