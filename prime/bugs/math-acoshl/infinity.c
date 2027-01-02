/* acoshl (INFINITY) must be INFINITY, without an error. */
#include <stdio.h>
#include <math.h>
#include <errno.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  volatile long double x = INFINITY;
  volatile double d = INFINITY;
  errno = 0;
  long double got = acoshl (x);
  int e = errno;
  printf ("%s: acoshl (INFINITY) = %Lg, errno %d; expected inf, errno 0; acosh (INFINITY) = %g\n",
	  got == INFINITY && e == 0 ? "ok" : "BUG", got, e, acosh (d));
}
