/* If expm1l() overflows, it doesn't raise FE_OVERFLOW, though math_errhandling
   has MATH_ERREXCEPT.  For the largest x that expl() doesn't check, errno isn't
   set either.  */
#include <errno.h>
#include <fenv.h>
#include <math.h>
#include <stdio.h>

#define T(f) \
  do { errno = 0; feclearexcept (FE_ALL_EXCEPT); r = f; e = errno; \
       o = !!fetestexcept (FE_OVERFLOW); \
       printf ("%s: %s = %Lg, FE_OVERFLOW %d, errno %d, expected FE_OVERFLOW 1, errno %d\n", \
	       o && e == ERANGE ? "ok" : "BUG", #f, r, o, e, ERANGE); } while (0)

int
main (void)
{
  volatile long double r, x = 12000, max = 0xb.17217f7d1cf79acp+10L;
  int e, o;

  setvbuf (stdout, NULL, _IONBF, 0);
  printf ("math_errhandling & MATH_ERREXCEPT = %d\n", math_errhandling & MATH_ERREXCEPT);
  T (expm1l (x));
  T (expm1l (max));
  puts ("The same in other files:");
  T (expl (x)); T (expl (max)); T (expm1 (x)); T (exp2l (20000)); T (sinhl (x)); T (coshl (x)); T (powl (x, x));
  return 0;
}
