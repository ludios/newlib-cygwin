/* Infinity and NaN are written as ".nf" and ".an", or crash. */
#include "common.h"
int main ()
{
  char b[200];
  int st;
  setvbuf (stdout, NULL, _IONBF, 0);
  strfmon (b, sizeof b, "%n", INFINITY);
  check ("strfmon (\"%n\", INFINITY)", b, "inf");
  strfmon (b, sizeof b, "%n", NAN);
  check ("strfmon (\"%n\", NAN)", b, "nan");
  if (!fork ())
    {
      strfmon (b, sizeof b, "%.3n", INFINITY);
      _exit (!strstr (b, "inf"));
    }
  wait (&st);
  printf ("%s strfmon (\"%%.3n\", INFINITY): child got signal %d, exit status %d, expected 0, 0\n", st ? "BUG" : "ok", WTERMSIG (st), WEXITSTATUS (st));
  setlocale (LC_ALL, "ar_KW.UTF-8");	/* frac_digits is 3 */
  if (!fork ())
    {
      strfmon (b, sizeof b, "%^!n", INFINITY);
      _exit (!strstr (b, "inf"));
    }
  wait (&st);
  printf ("%s %s: strfmon (\"%%^!n\", INFINITY): child got signal %d, exit status %d, expected 0, 0\n", st ? "BUG" : "ok", setlocale (LC_ALL, NULL), WTERMSIG (st), WEXITSTATUS (st));
}
