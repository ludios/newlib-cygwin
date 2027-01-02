/* acoshl (NAN) must return NaN without setting errno. */
#include <stdio.h>
#include <math.h>
#include <errno.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  volatile long double x = NAN;
  volatile double d = NAN;
  errno = 0;
  long double got = acoshl (x);
  int e = errno;
  errno = 0;
  acosh (d);
  printf ("%s: acoshl (NAN) = %Lg, errno %d; expected nan, errno 0; acosh (NAN) leaves errno %d\n",
	  isnan (got) && e == 0 ? "ok" : "BUG", got, e, errno);
}
