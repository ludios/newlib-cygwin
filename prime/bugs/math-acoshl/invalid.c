/* acoshl (x) with x < 1 must raise FE_INVALID, as math_errhandling contains
   MATH_ERREXCEPT. */
#include <stdio.h>
#include <math.h>
#include <fenv.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  volatile long double x = 0.5L;
  volatile double d = 0.5;
  feclearexcept (FE_ALL_EXCEPT);
  long double got = acoshl (x);
  int raised = fetestexcept (FE_INVALID);
  feclearexcept (FE_ALL_EXCEPT);
  acosh (d);
  int raised_d = fetestexcept (FE_INVALID);
  printf ("%s: acoshl (0.5) = %Lg, FE_INVALID %s; expected: raised; acosh (0.5): %s; math_errhandling & MATH_ERREXCEPT = %d\n",
	  raised || !(math_errhandling & MATH_ERREXCEPT) ? "ok" : "BUG", got, raised ? "raised" : "not raised",
	  raised_d ? "raised" : "not raised", math_errhandling & MATH_ERREXCEPT);
}
