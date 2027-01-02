/* "#" doesn't make up for the "(" of negative amounts, so columns aren't aligned. */
#include "common.h"
int main ()
{
  char p[200], n[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  set ("en_US.UTF-8");
  static const char *f[] = { "%(#5n", "%#5n" };
  for (int i = 0; i < 2; i++)
    {
      strfmon (p, sizeof p, f[i], 123.45);
      strfmon (n, sizeof n, f[i], -123.45);
      printf ("%s strfmon (\"%s\") writes \"%s\" for 123.45 and \"%s\" for -123.45, expected the same column for \"$\"\n",
	      strchr (p, '$') - p == strchr (n, '$') - n ? "ok" : "BUG", f[i], p, n);
    }
}
