/* powl() with an exponent that isn't an integer loses up to 14 bits. */
#include <math.h>
#include <stdio.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  volatile long double x = 100, y = 1.5L;
  long double r = powl (x, y);
  printf ("%s: powl (100, 1.5) = %.17Lf, as int %d; expected 1000 (pow() gives %.17f)\n",
	  r == 1000 ? "ok" : "BUG", r, (int) r, pow (x, y));
  x = 3; y = 10000.5L;
  r = powl (x, y);
  /* 3 ^ 10000.5 */
  long double want = 2.82558140595033279532e+4771L, ulp = nextafterl (want, INFINITY) - want;
  printf ("%s: powl (3, 10000.5) = %.20Lg, off by %.0Lf ulp; expected %.20Lg\n",
	  fabsl (r - want) <= 2 * ulp ? "ok" : "BUG", r, fabsl (r - want) / ulp, want);
}
