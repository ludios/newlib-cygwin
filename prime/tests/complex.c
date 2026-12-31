/* complex.c: the complex functions for double and float */

#include "test.h"
#include <complex.h>
#include <float.h>
#include <math.h>

/* Cygwin 3.6 doesn't have these. */
#ifndef CMPLX
#define CMPLX(x, y) __builtin_complex ((double) (x), (double) (y))
#define CMPLXF(x, y) __builtin_complex ((float) (x), (float) (y))
#endif

/* Return the number, without the compiler knowing it, so that it can't replace
   the call of a function by the result. */
static double
unknown (double number)
{
  volatile double result = number;
  return result;
}

/* Whether a part of a result is right: exactly for a NaN, an infinity, or a
   zero with its sign, and to a few units in the last place otherwise */
static bool
is_right (double part, double expected, double epsilon)
{
  if (isnan (expected))
    {
      return isnan (part);
    }
  if (expected == 0 || isinf (expected))
    {
      return part == expected && !signbit (part) == !signbit (expected);
    }
  return fabs (part - expected) <= 16 * epsilon * fabs (expected);
}

static bool
compare (const char *name, double x, double y, double complex result,
	 double real, double imaginary, double epsilon)
{
  if (is_right (creal (result), real, epsilon)
      && is_right (cimag (result), imaginary, epsilon))
    {
      return true;
    }
  fprintf (stderr, "        %s (%.17g, %.17g) = (%.17g, %.17g), not (%.17g, %.17g)\n",
	   name, x, y, creal (result), cimag (result), real, imaginary);
  return false;
}

/* Whether FUNCTION (x + yi) is REAL + IMAGINARY i.  The first one is for the
   functions for double, the second one for those for float, and the third one
   for both of them.  The numbers aren't written as x + y * I, because that
   changes infinities, NaNs and the signs of zeros. */
#define GIVES(function, x, y, real, imaginary) \
  compare (#function, x, y, function (CMPLX (unknown (x), unknown (y))), \
	   real, imaginary, DBL_EPSILON)
#define GIVES_FLOAT(function, x, y, real, imaginary) \
  compare (#function, x, y, function (CMPLXF (unknown (x), unknown (y))), \
	   real, imaginary, FLT_EPSILON)
#define BOTH_GIVE(function, x, y, real, imaginary) \
  (GIVES (function, x, y, real, imaginary) \
   && GIVES_FLOAT (function##f, x, y, real, imaginary))

/*** Arcus tangent ***/

TEST (catan, 10, "catan() and catanh() of ordinary numbers")
{
  CHECK (BOTH_GIVE (catan, 1, 2, 1.3389725222944936, 0.40235947810852509));
  CHECK (BOTH_GIVE (catan, 3, -0.25, 1.2509114353815838,
		    -0.024865198382659502));
  CHECK (BOTH_GIVE (catan, 1, 0, M_PI_4, 0));
  CHECK (BOTH_GIVE (catanh, 2, 1, 0.40235947810852509, 1.3389725222944936));
  CHECK (BOTH_GIVE (catanh, -0.25, 3, -0.024865198382659502,
		    1.2509114353815838));
}

FIX (catan_axis, 10, "catan() is finite above i, and infinite at i")
{
  CHECK (BOTH_GIVE (catan, 0, 2, M_PI_2, 0.54930614433405485));
  CHECK (BOTH_GIVE (catan, 0, 1, 0, INFINITY));
  CHECK (BOTH_GIVE (catanh, 2, 0, 0.54930614433405485, M_PI_2));
}

FIX (catan_side, 10, "the real part of catan() has the sign of that of z")
{
  CHECK (BOTH_GIVE (catan, 0x1p60, 0, M_PI_2, 0));
  CHECK (BOTH_GIVE (catan, -0x1p60, 0, -M_PI_2, 0));
  CHECK (BOTH_GIVE (catan, 0, -2, M_PI_2, -0.54930614433405485));
  CHECK (BOTH_GIVE (catan, -0.0, -2, -M_PI_2, -0.54930614433405485));
}

FIX (catan_small, 10, "catan() is exact if the imaginary part is small")
{
  CHECK (BOTH_GIVE (catan, 0, 0x1p-10, 0, 0.00097656281044103584));
  CHECK (BOTH_GIVE (catan, 0, 0x1p-60, 0, 0x1p-60));
  CHECK (BOTH_GIVE (catan, 1000, 1, 1.5697963281282268, 9.9999800000533332e-7));
  CHECK (BOTH_GIVE (catanh, 0x1p-60, 0, 0x1p-60, 0));
}

FIX (catan_huge, 10, "catan() of huge and infinite numbers is a finite number")
{
  CHECK (GIVES (catan, 0x1p600, 1, M_PI_2, 0));
  CHECK (GIVES_FLOAT (catanf, 0x1p80, 1, M_PI_2, 0));
  CHECK (BOTH_GIVE (catan, INFINITY, 0, M_PI_2, 0));
  CHECK (BOTH_GIVE (catan, 1, -INFINITY, M_PI_2, -0.0));
  CHECK (BOTH_GIVE (catanh, -INFINITY, NAN, -0.0, NAN));
}

FIX (catan_zeros, 10, "catan() and catanh() keep zeros and their signs")
{
  CHECK (BOTH_GIVE (catan, 0, -1, 0, -INFINITY));
  CHECK (BOTH_GIVE (catan, -0.0, 0.5, -0.0, 0.54930614433405485));
  CHECK (BOTH_GIVE (catan, 1, -0.0, M_PI_4, -0.0));
  CHECK (BOTH_GIVE (catanh, 0.5, -0.0, 0.54930614433405485, -0.0));
}

FIX (catan_pole, 10, "catan() is exact very close to i and -i")
{
  CHECK (GIVES (catan, 0x1p-600, 1, M_PI_4, 208.29072775826357));
  CHECK (GIVES (catan, 0x1p-600, -1, M_PI_4, -208.29072775826357));
  CHECK (GIVES (catan, 0x1p-27, 1, 0.78539816526009346, 9.7040605278392343));
  CHECK (GIVES_FLOAT (catanf, 0x1p-80, 1, M_PI_4, 28.072460812677785));
  CHECK (GIVES_FLOAT (catanf, 0x1p-12, 1, 0.78545919855339514,
		      4.5054566773649348));
}
