/* expm1l(x) returns x / ln(2) instead of e^x - 1 if |x| < ln(2), because
   expm1.def.h tests _x86_64__ instead of __x86_64__ and so leaves out f2xm1.  */
#include <math.h>
#include <stdio.h>

int
main (void)
{
  static const struct { long double x, want; } t[] = {
    {  0.5L,   6.4872127070012814684865e-1L },
    { -0.5L,  -3.9346934028736657639621e-1L },
    {  0.1L,   1.0517091807564762481171e-1L },
    {  0.69L,  9.9371553324308232889965e-1L },
    { -0.69L, -4.9842393093394446608292e-1L },
    {  1e-10L, 1.0000000000500000000017e-10L },
    {  1e-30L, 1.0000000000000000000000e-30L },
    {  1.0L,   1.7182818284590452353603L },
  };

  setvbuf (stdout, NULL, _IONBF, 0);
  for (size_t i = 0; i < sizeof t / sizeof *t; i++)
    {
      long double got = expm1l (t[i].x);
      int bad = fabsl (got - t[i].want) > 1e-15L * fabsl (t[i].want);
      printf ("%s: expm1l (%Lg) = %.17Lg, expected %.17Lg (expm1: %.17g)\n",
	      bad ? "BUG" : "ok", t[i].x, got, t[i].want, expm1 (t[i].x));
    }
  return 0;
}
