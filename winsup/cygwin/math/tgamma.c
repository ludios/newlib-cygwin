/* tgamma.c: gamma function

This file is part of Cygwin.

This software is a copyrighted work licensed under the terms of the
Cygwin license.  Please consult the file "CYGWIN_LICENSE" for
details. */

#include <errno.h>
#include <math.h>

/* newlib's tgamma() is exp (lgamma (x)), which is wrong by up to 1600 ulps,
   so (int) tgamma (6) is 119.  This one is within one ulp. */
double
tgamma (double x)
{
  double y;

  /* The poles.  Raise the invalid flag, or the divide-by-zero flag. */
  if (x < 0.0 && floor (x) == x)
    {
      errno = EDOM;
      return (x - x) / (x - x);
    }
  if (x == 0.0)
    {
      errno = ERANGE;
      return 1.0 / x;
    }

  y = tgammal (x);
  if (isfinite (x) && (isinf (y) || y == 0.0))
    errno = ERANGE;
  return y;
}
