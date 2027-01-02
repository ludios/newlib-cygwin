/* powl() doesn't report overflow, underflow and poles, unlike pow(). */
#include <errno.h>
#include <fenv.h>
#include <math.h>
#include <stdio.h>

static void check (long double x, long double y, int want, int wantflag, const char *flag)
{
  volatile long double a = x, b = y;
  volatile double c = x, d = y;
  errno = 0;
  feclearexcept (FE_ALL_EXCEPT);
  volatile long double r = powl (a, b);
  int e = errno, f = fetestexcept (wantflag);
  errno = 0;
  pow (c, d);
  printf ("%s: powl (%Lg, %Lg) = %Lg, errno %d, %s %s; expected errno %d and the flag (pow() sets errno %d)\n",
	  e == want && f ? "ok" : "BUG", x, y, r, e, flag, f ? "set" : "not set", want, errno);
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  check (10, 5000, ERANGE, FE_OVERFLOW, "FE_OVERFLOW");
  check (10, 5000.5L, ERANGE, FE_OVERFLOW, "FE_OVERFLOW");
  check (10, -5000, ERANGE, FE_UNDERFLOW, "FE_UNDERFLOW");
  check (0, -1, ERANGE, FE_DIVBYZERO, "FE_DIVBYZERO");
  check (-2, 0.5L, EDOM, FE_INVALID, "FE_INVALID");
}
