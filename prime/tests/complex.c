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

/* The same for long double, but only as exact as double */
#define GIVES_LONG(function, x, y, real, imaginary) \
  compare (#function, x, y, \
	   function (__builtin_complex ((long double) unknown (x), \
					(long double) unknown (y))), \
	   real, imaginary, DBL_EPSILON)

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

/*** Arcus sine and cosine ***/

TEST (casin, 10, "casin(), cacos(), casinh() and cacosh() of ordinary numbers")
{
  CHECK (BOTH_GIVE (casin, 1.5, 2, 0.60651151819975475, 1.6224941488715938));
  CHECK (BOTH_GIVE (cacos, 1.5, 2, 0.96428480859514187, -1.6224941488715938));
  CHECK (BOTH_GIVE (casinh, 1.5, 2, 1.6004100552346136, 0.88776514618390509));
  CHECK (BOTH_GIVE (cacosh, 1.5, 2, 1.6224941488715938, 0.96428480859514187));
  CHECK (BOTH_GIVE (cacosh, 1, 0, 0, 0));
}

FIX (casin_large, 10, "casin() etc. are exact in both half planes")
{
  CHECK (BOTH_GIVE (casin, 0, 0x1p30, 0, 21.487562597358305));
  CHECK (BOTH_GIVE (casin, 100, 100, 0.78538566339745482, 5.6448909570623843));
  CHECK (BOTH_GIVE (casinh, 0x1p30, 0, 21.487562597358305, 0));
  CHECK (BOTH_GIVE (cacos, -0x1p30, 0, M_PI, -21.487562597358305));
}

FIX (casin_small, 10, "casin() is exact if the imaginary part is small")
{
  CHECK (BOTH_GIVE (casin, 0, 0x1p-60, 0, 0x1p-60));
  CHECK (BOTH_GIVE (casin, 0.5, -0x1p-60, M_PI / 6, -1.0015430658247729e-18));
  CHECK (BOTH_GIVE (casinh, 0x1p-60, 0, 0x1p-60, 0));
  CHECK (BOTH_GIVE (cacosh, 1 + 0x1p-20, 0, 0.0013810678222475812, 0));
}

FIX (casin_cut, 10, "the sign of zero tells casin() the side of a branch cut")
{
  CHECK (BOTH_GIVE (casin, 2, 0, M_PI_2, 1.3169578969248167));
  CHECK (BOTH_GIVE (casin, 2, -0.0, M_PI_2, -1.3169578969248167));
  CHECK (BOTH_GIVE (casin, -2, 0, -M_PI_2, 1.3169578969248167));
  CHECK (BOTH_GIVE (casin, -2, -0.0, -M_PI_2, -1.3169578969248167));
  CHECK (BOTH_GIVE (cacos, 2, 0, 0, -1.3169578969248167));
  CHECK (BOTH_GIVE (cacos, 2, -0.0, 0, 1.3169578969248167));
  CHECK (BOTH_GIVE (cacosh, -2, 0, 1.3169578969248167, M_PI));
  CHECK (BOTH_GIVE (cacosh, -2, -0.0, 1.3169578969248167, -M_PI));
}

FIX (casin_huge, 10, "casin() etc. of huge and infinite numbers aren't NaN")
{
  CHECK (GIVES (casin, 0x1p600, -1, M_PI_2, -416.58145551652713));
  CHECK (GIVES_FLOAT (casinf, 0x1p80, -1, M_PI_2, -56.14492162535557));
  CHECK (BOTH_GIVE (casin, INFINITY, 1, M_PI_2, INFINITY));
  CHECK (BOTH_GIVE (casin, 1, -INFINITY, 0, -INFINITY));
  CHECK (BOTH_GIVE (cacos, -INFINITY, INFINITY, 3 * M_PI_4, -INFINITY));
  CHECK (BOTH_GIVE (cacosh, INFINITY, NAN, INFINITY, NAN));
}

FIX (casin_near_one, 10, "casin() and cacos() are exact close to 1")
{
  CHECK (GIVES (casin, 1 - 0x1p-27, 0, 1.5706742564823208, 0));
  CHECK (GIVES (cacos, 1 - 0x1p-27, 0, 0.00012207031257579123, -0.0));
  CHECK (GIVES_FLOAT (cacosf, 1 - 0x1p-12, 0, 0.02209753650316094, -0.0));
  CHECK (GIVES_FLOAT (cacosf, 1 - 0x1p-24, -0x1.8p-24, 0.00040872783927626379,
		      0.00021874450514003672));
}

FIX (casin_zeros, 10, "casin() and casinh() keep zeros and their signs")
{
  for (int i = 0; i < 2; i++)
    {
      double zero = i == 0 ? 0 : -0.0;
      CHECK (BOTH_GIVE (casin, zero, zero, zero, zero));
      CHECK (BOTH_GIVE (casin, zero, -zero, zero, -zero));
      CHECK (BOTH_GIVE (casinh, zero, zero, zero, zero));
      CHECK (BOTH_GIVE (casinh, zero, -zero, zero, -zero));
    }
  CHECK (BOTH_GIVE (casin, 0, NAN, 0, NAN));
  CHECK (BOTH_GIVE (casinh, NAN, -0.0, NAN, -0.0));
  CHECK (BOTH_GIVE (cacosh, 0, NAN, NAN, M_PI_2));
}

/*** Tangent ***/

TEST (ctan, 10, "ctan() and ctanh() of ordinary numbers")
{
  CHECK (BOTH_GIVE (ctan, 1, 0.5, 0.80687741216308497, 1.0428307283443611));
  CHECK (BOTH_GIVE (ctan, 0.75, -2, 0.036432889375718317,
		    -0.99674739990460322));
  CHECK (BOTH_GIVE (ctanh, 0.5, 1, 1.0428307283443611, 0.80687741216308497));
  CHECK (BOTH_GIVE (ctanh, -2, 0.75, -0.99674739990460322,
		    0.036432889375718317));
}

FIX (ctan_overflow, 10, "ctan() is +-i far away from the real axis")
{
  CHECK (BOTH_GIVE (ctan, 1, 400, 0, 1));
  CHECK (BOTH_GIVE (ctan, 1, -INFINITY, 0, -1));
  CHECK (BOTH_GIVE (ctanh, 400, 1, 1, 0));
  CHECK (BOTH_GIVE (ctanh, -INFINITY, INFINITY, -1, 0));
}

FIX (ctan_poles, 10, "ctan() and ctanh() are exact around their poles")
{
  CHECK (GIVES (ctan, M_PI_2 + 0.2, 0.2, -2.433691576037943,
		2.5670194917320907));
  CHECK (GIVES (ctanh, 0, M_PI_2, 0, 16331239353195370));
  CHECK (GIVES (ctanh, 0x1p-20, M_PI_2, 1048576.0000003179,
		0.000067325669779038310));
  CHECK (GIVES_FLOAT (ctanf, M_PI_2 + 0.2, 0.2, -2.4336915480704144,
		      2.5670198402542924));
  CHECK (GIVES_FLOAT (ctanhf, 0, M_PI_2, 0, -22877332.42885646));
  CHECK (GIVES_FLOAT (ctanhf, 0x1p-20, M_PI_2, 1046377.7476001289,
		      -47960.425302161424));
}

FIX (ctan_far, 10, "ctan() is the same as tan() for large real numbers")
{
  CHECK (GIVES (ctan, 1000000000000006, 0, tan (unknown (1000000000000006)),
		0));
  CHECK (GIVES_FLOAT (ctanf, 13176796, 0, tanf (unknown (13176796)), 0));
}

FIX (ctan_farthest, 10, "ctan() and ctanh() of the largest finite numbers")
{
  CHECK (GIVES (ctan, DBL_MAX, 0, tan (unknown (DBL_MAX)), 0));
  CHECK (GIVES (ctanh, 1, 0x1p1023, 0.87860631188830687,
		-0.22546279249975451));
  CHECK (GIVES_FLOAT (ctanf, FLT_MAX, 0, tanf (unknown (FLT_MAX)), 0));
  CHECK (GIVES_FLOAT (ctanhf, 1, 0x1p127, 0.91013340476761838,
		      0.24463593911927909));
}

FIX (ctan_nan, 10, "ctan() and ctanh() keep a zero next to a NaN")
{
  CHECK (BOTH_GIVE (ctan, 0, NAN, 0, NAN));
  CHECK (BOTH_GIVE (ctan, NAN, -0.0, NAN, -0.0));
  CHECK (BOTH_GIVE (ctan, -0.0, INFINITY, -0.0, 1));
  CHECK (BOTH_GIVE (ctanh, 0, INFINITY, 0, NAN));
}

FIX (ctan_zeros, 10, "ctan() and ctanh() keep the sign of zero")
{
  CHECK (BOTH_GIVE (ctan, -0.0, 0.5, -0.0, 0.46211715726000976));
  CHECK (BOTH_GIVE (ctanh, -0.0, M_PI_4, -0.0, 1));
  CHECK (BOTH_GIVE (ctanh, -0.0, 0, -0.0, 0));
}

/*** Square root ***/

TEST (csqrt, 10, "csqrt() of finite numbers")
{
  CHECK (BOTH_GIVE (csqrt, 3, -4, 2, -1));
  CHECK (BOTH_GIVE (csqrt, 5, 12, 3, 2));
  CHECK (BOTH_GIVE (csqrt, -4, 3, M_SQRT1_2, 3 * M_SQRT1_2));
  CHECK (BOTH_GIVE (csqrt, 0, 2, 1, 1));
  CHECK (BOTH_GIVE (csqrt, 4, -0.0, 2, -0.0));
  CHECK (BOTH_GIVE (csqrt, -0.0, 0, 0, 0));
  /* The squares and the sum of the largest and smallest numbers don't fit. */
  CHECK (GIVES (csqrt, DBL_MAX, DBL_MAX, 1.09868411346781 * 0x1p512,
		0.45508986056222734 * 0x1p512));
  CHECK (GIVES (csqrt, 0x3p-1074, 0x4p-1074, 0x2p-537, 0x1p-537));
  CHECK (GIVES_FLOAT (csqrtf, FLT_MAX, FLT_MAX, 1.09868411346781 * 0x1p64,
		      0.45508986056222734 * 0x1p64));
  CHECK (GIVES_FLOAT (csqrtf, 0x3p-148, 0x4p-148, 0x2p-74, 0x1p-74));
}

FIX (csqrt_cut, 10, "csqrt() of negative numbers looks at the sign of zero")
{
  CHECK (BOTH_GIVE (csqrt, -4, 0, 0, 2));
  CHECK (BOTH_GIVE (csqrt, -4, -0.0, 0, -2));
}

FIX (csqrt_infinite, 10, "csqrt() of infinite numbers")
{
  CHECK (BOTH_GIVE (csqrt, 1, INFINITY, INFINITY, INFINITY));
  CHECK (BOTH_GIVE (csqrt, NAN, -INFINITY, INFINITY, -INFINITY));
  CHECK (BOTH_GIVE (csqrt, INFINITY, -1, INFINITY, -0.0));
  CHECK (BOTH_GIVE (csqrt, INFINITY, NAN, INFINITY, NAN));
  CHECK (BOTH_GIVE (csqrt, -INFINITY, -1, 0, -INFINITY));
}

/*** Exponential function, sine and cosine ***/

TEST (cexp, 10, "cexp(), csin() etc. of ordinary numbers")
{
  CHECK (BOTH_GIVE (cexp, 1, 2, -1.1312043837568136, 2.4717266720048189));
  CHECK (BOTH_GIVE (ccosh, 1, 2, -0.64214812471551996, 1.0686074213827783));
  CHECK (BOTH_GIVE (csinh, 1, 2, -0.48905625904129367, 1.4031192506220406));
  CHECK (BOTH_GIVE (ccos, 1, 2, 2.0327230070196655, -3.0518977991518001));
  CHECK (BOTH_GIVE (csin, 1, 2, 3.1657785132161681, 1.9596010414216059));
}

FIX (cexp_overflow, 10, "cexp(), csin() etc. of large numbers are infinite")
{
  CHECK (BOTH_GIVE (cexp, 10000, 0, INFINITY, 0));
  CHECK (BOTH_GIVE (cexp, 10000, 1, INFINITY, INFINITY));
  CHECK (BOTH_GIVE (cexp, INFINITY, -0.0, INFINITY, -0.0));
  CHECK (BOTH_GIVE (ccosh, -10000, 1, INFINITY, -INFINITY));
  CHECK (BOTH_GIVE (csinh, -10000, 1, -INFINITY, INFINITY));
  CHECK (BOTH_GIVE (ccos, 1, 10000, INFINITY, -INFINITY));
  CHECK (BOTH_GIVE (csin, 1, -10000, INFINITY, -INFINITY));
}

FIX (cexp_large, 10, "cexp() etc. are finite where only exp() is too large")
{
  CHECK (GIVES (cexp, 710, 0.75, 1.6345891035228983e308,
		1.5227774223050871e308));
  CHECK (GIVES (ccosh, 710.5, 0.75, 1.3474909119164281e308,
		1.2553177633481544e308));
  CHECK (GIVES (csinh, 710.5, 0.75, 1.3474909119164281e308,
		1.2553177633481544e308));
  CHECK (GIVES_FLOAT (cexpf, 89, 0.75, 3.2849997253430828e38,
		      3.0602941150468663e38));
  CHECK (GIVES_FLOAT (ccoshf, 89.5, 0.75, 2.7080244607086097e38,
		      2.5227860010380968e38));
  CHECK (GIVES_FLOAT (csinhf, 89.5, 0.75, 2.7080244607086097e38,
		      2.5227860010380968e38));
}

FIX (cexp_zeros, 10, "csin(), cexp() etc. keep zeros and their signs")
{
  CHECK (BOTH_GIVE (csin, -0.0, 1, -0.0, 1.1752011936438015));
  CHECK (BOTH_GIVE (csin, NAN, -0.0, NAN, -0.0));
  CHECK (BOTH_GIVE (csinh, -0.0, 1, -0.0, 0.8414709848078965));
  CHECK (BOTH_GIVE (csinh, -0.0, INFINITY, -0.0, NAN));
  CHECK (BOTH_GIVE (cexp, NAN, -0.0, NAN, -0.0));
}

/*** Logarithm and power ***/

TEST (clog, 10, "clog(), clog10() and cpow() of ordinary numbers")
{
  CHECK (BOTH_GIVE (clog, 3, 4, 1.6094379124341004, 0.92729521800161223));
  CHECK (BOTH_GIVE (clog, -1, -0.0, 0, -M_PI));
  CHECK (BOTH_GIVE (clog, 0, 0, -INFINITY, 0));
  CHECK (BOTH_GIVE (clog10, 60, 80, 2, 0.40271919627337306));
  CHECK (compare ("cpow", 1, 2, cpow (CMPLX (unknown (1), 2), 2), -3, 4,
		  DBL_EPSILON));
  CHECK (compare ("cpowf", 1, 2, cpowf (CMPLXF (unknown (1), 2), 2), -3, 4,
		  FLT_EPSILON));
}

FIX (clog_infinite, 10, "clog() and cpow() don't replace infinity by a NaN")
{
  CHECK (BOTH_GIVE (clog, -INFINITY, NAN, INFINITY, NAN));
  CHECK (BOTH_GIVE (clog10, NAN, INFINITY, INFINITY, NAN));
  double complex power = cpow (unknown (10), 10000);
  float complex power_float = cpowf (unknown (10), 10000);
  CHECK (creal (power) == INFINITY && cimag (power) == 0);
  CHECK (crealf (power_float) == INFINITY && cimagf (power_float) == 0);
}

FIX (cpow_zero, 10, "cpow() of zero and a negative number is infinite")
{
  CHECK (creal (cpow (unknown (0), -1)) == INFINITY);
  CHECK (crealf (cpowf (unknown (0), -1)) == INFINITY);
  CHECK (cpow (unknown (0), 2) == 0 && cpowf (unknown (0), 2) == 0);
}

/*** The functions for long double, which have code of their own ***/

FIX (asinhl, 10, "asinhl() of zero and of huge numbers")
{
  volatile long double zero = 0, huge = 1e3000L;
  CHECK (asinhl (zero) == 0 && !signbit (asinhl (zero)));
  CHECK (asinhl (-zero) == 0 && signbit (asinhl (-zero)));
  CHECK (fabsl (asinhl (huge) - 6908.448426162702L) < 1e-9L);
  CHECK (fabsl (asinhl (-huge) + 6908.448426162702L) < 1e-9L);
}

TEST (casinl, 10, "casinl() and casinhl() of ordinary numbers")
{
  CHECK (GIVES_LONG (casinhl, 1, 2, 1.4693517443681852, 1.0634400235777521));
  CHECK (GIVES_LONG (casinhl, 0, 0, 0, 0));
  CHECK (GIVES_LONG (casinl, 0.5, -1, 0.34943906285721327,
		     -0.92613303135018243));
  CHECK (GIVES_LONG (casinl, 0, NAN, 0, NAN));
  CHECK (GIVES_LONG (casinl, INFINITY, 1, M_PI_2, INFINITY));
}

FIX (casinl_exact, 10, "casinl() and casinhl() don't lose digits")
{
  CHECK (GIVES_LONG (casinhl, -3, 0.25, -1.8214041607957312,
		     0.078917280198703268));
  CHECK (GIVES_LONG (casinhl, -1e10, 1, -23.718998110500401, 1e-10));
  CHECK (GIVES_LONG (casinl, 1, 1e10, 1e-10, 23.718998110500401));
  CHECK (GIVES_LONG (casinhl, 1e-10, 1e-10, 1e-10, 1e-10));
  CHECK (GIVES_LONG (casinl, 0.5, 1e-20, 0.52359877559829893,
		     1.1547005383792515e-20));
  CHECK (GIVES_LONG (casinl, 2, 0, M_PI_2, 1.3169578969248166));
}

TEST (cacosl, 10, "cacosl() and cacoshl() of ordinary numbers")
{
  CHECK (GIVES_LONG (cacosl, 1, 2, 1.1437177404024206, -1.5285709194809982));
  CHECK (GIVES_LONG (cacosl, 1, -2, 1.1437177404024206, 1.5285709194809982));
  CHECK (GIVES_LONG (cacoshl, 1, 2, 1.5285709194809982, 1.1437177404024206));
  CHECK (GIVES_LONG (cacoshl, -3, -0.25, 1.7668693026241513,
		     -3.0534758313854544));
  CHECK (GIVES_LONG (cacoshl, 0, 0, 0, M_PI_2));
  CHECK (GIVES_LONG (cacosl, -INFINITY, 1, M_PI, -INFINITY));
}

FIX (cacosl_exact, 10, "cacosl() and cacoshl() don't lose digits")
{
  CHECK (GIVES_LONG (cacosl, 1 - 0x1p-40, 0, 1.3486991523487112e-06, -0.0));
  CHECK (GIVES_LONG (cacosl, 1e10, 1e-5, 1e-15, -23.718998110500401));
  CHECK (GIVES_LONG (cacosl, 0.5, 1e-20, 1.0471975511965979,
		     -1.1547005383792515e-20));
  CHECK (GIVES_LONG (cacoshl, 0.5, -1e-20, 1.1547005383792515e-20,
		     -1.0471975511965979));
  CHECK (GIVES_LONG (cacoshl, 0, NAN, NAN, M_PI_2));
}

TEST (catanl, 10, "catanl() and catanhl() of ordinary numbers")
{
  CHECK (GIVES_LONG (catanl, 1, 2, 1.3389725222944935, 0.40235947810852507));
  CHECK (GIVES_LONG (catanhl, 2, 1, 0.40235947810852507, 1.3389725222944935));
  CHECK (GIVES_LONG (catanhl, 1, 0, INFINITY, 0));
  CHECK (GIVES_LONG (catanl, -0.0, 0.0, -0.0, 0.0));
  CHECK (GIVES_LONG (catanl, INFINITY, -1, M_PI_2, -0.0));
}

FIX (catanl_exact, 10, "catanl() and catanhl() don't lose digits")
{
  CHECK (GIVES_LONG (catanhl, 1e-10, 1e-10, 1e-10, 1e-10));
  CHECK (GIVES_LONG (catanhl, -1e-25, 0.5, -8e-26, 0.46364760900080609));
  CHECK (GIVES_LONG (catanhl, 1e25, 1, 1e-25, M_PI_2));
  CHECK (GIVES_LONG (catanl, 1, 1e-25, M_PI_4, 5e-26));
  CHECK (GIVES_LONG (catanl, 1e-25, 1, M_PI_4, 29.128887252705542));
}

TEST (ctanl, 10, "ctanl() and ctanhl() of ordinary numbers")
{
  CHECK (GIVES_LONG (ctanl, 1, 0.5, 0.80687741216308495, 1.0428307283443612));
  CHECK (GIVES_LONG (ctanhl, 0.5, 1, 1.0428307283443612, 0.80687741216308495));
  CHECK (GIVES_LONG (ctanhl, -0.0, 0.0, -0.0, 0.0));
  CHECK (GIVES_LONG (ctanhl, INFINITY, 1, 1, 0));
  CHECK (GIVES_LONG (ctanhl, NAN, 0, NAN, 0));
}

FIX (ctanl_overflow, 10, "ctanl() is +-i far away from the real axis")
{
  CHECK (GIVES_LONG (ctanl, 1, 6000, 0, 1));
  CHECK (GIVES_LONG (ctanl, 1, -DBL_MAX, 0, -1));
  CHECK (GIVES_LONG (ctanhl, -6000, 1, -1, 0));
}

FIX (ctanl_poles, 10, "ctanl() and ctanhl() are exact around their poles")
{
  CHECK (GIVES_LONG (ctanhl, 1e-5, 1.5707, 1066.2286445019622,
		     10270.638730967812));
  CHECK (GIVES_LONG (ctanl, 1.5707, 1e-5, 10270.638730967812,
		     1066.2286445019622));
  CHECK (GIVES_LONG (ctanhl, 0, INFINITY, 0, NAN));
}
