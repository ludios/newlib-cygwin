/* munlock() fails if any page isn't locked. */
#include "common.h"

int
main ()
{
  setup ();
  char *p = map (NULL, page, RW, ANON, -1, 0);
  /* Two secrets in one page. */
  mlock (p, 32);
  mlock (p + 32, 32);
  int r1 = munlock (p, 32);
  int r2 = munlock (p + 32, 32);
  printf ("%s: munlock() = %d, second munlock() = %d (%s), expected 0 and 0\n",
	  r1 || r2 ? "BUG" : "ok", r1, r2, r2 ? strerror (errno) : "");
}
