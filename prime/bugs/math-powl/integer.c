/* powl() with a large integer as exponent is less exact than pow(). */
#include <math.h>
#include <stdio.h>

static void check (long double x, long double y, long double want)
{
  volatile long double a = x, b = y;
  long double r = powl (a, b), ulp = nextafterl (want, INFINITY) - want;
  printf ("%s: powl (%.20Lg, %.0Lf) = %.20Lg, off by %.0Lf ulp; expected %.20Lg; pow() %.17g\n",
	  fabsl (r - want) <= 2 * ulp ? "ok" : "BUG", x, y, r, fabsl (r - want) / ulp, want, pow (a, b));
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  check (1 + 0x1p-30L, 0x1p30L, 2.71828182719324662094L);
  check (1 + 0x1p-30L, 2147483647, 7.38905608516746074746L);
  check (10, -20, 1e-20L);
  check (10, -4900, 1e-4900L);
}
