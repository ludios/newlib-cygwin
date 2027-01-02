/* acoshl (x) for x just above 1 must be exact to a few units in the last place.
   The expected values were calculated with 400 bits. */
#include <stdio.h>
#include <math.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const struct { const char *name; long double x, want; } t[] = {
    { "1 + 3 * LDBL_EPSILON", 0x8000000000000003p-63L, 0xddb3d742c265539dp-94L },
    { "1 + DBL_EPSILON", 0x8000000000000800p-63L, 0xb504f333f9de6393p-89L },
    { "1 + 7 * 2^-50", 0x800000000000e000p-63L, 0xef77508b41fa2617p-87L },
    { "1 + 2^-40", 0x8000000000800000p-63L, 0xb504f333f9cf4ec5p-83L },
    { "1 + 2^-30", 0x8000000200000000p-63L, 0xb504f333bd8768c9p-78L },
  };
  for (int i = 0; i < sizeof t / sizeof *t; i++)
    {
      volatile long double x = t[i].x;
      volatile double d = t[i].x;
      long double got = acoshl (x), err = fabsl (got - t[i].want) / t[i].want;
      long double derr = fabsl (acosh (d) - t[i].want) / t[i].want;
      printf ("%s: acoshl (%s) = %.19Lg; expected %.19Lg; relative error %.1Le",
	      err < 1e-18L ? "ok" : "BUG", t[i].name, got, t[i].want, err);
      if (d == x)
	printf (", that of acosh() is %.1Le", derr);
      puts ("");
    }
}
