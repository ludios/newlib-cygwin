/* libm.c: tests of the mathematical functions, except for complex numbers

   test.h describes how to run them. */

#include "test.h"
#include <fenv.h>
#include <float.h>
#include <math.h>
#include <semaphore.h>

/* The compiler must not calculate the results itself. */
static double
opaque (double x)
{
  volatile double y = x;
  return y;
}

/* Whether an expression sets errno to that, and has that value.  NAN stands for
   any NaN. */
#define RETURNS(expression, value, error) \
  (errno = 0, is_same (expression, value) && errno == (error))

static bool
is_same (long double a, long double b)
{
  return isnan (b) ? isnan (a) : a == b && !signbit (a) == !signbit (b);
}

FIX (llround, 5, "llround() returns big numbers exactly")
{
  CHECK (llround (opaque (1e18)) == 1000000000000000000);
  CHECK (llround (opaque (-1e18)) == -1000000000000000000);
  CHECK (llround (opaque (0x1.fffffffffffffp62)) == 0x7ffffffffffffc00);
  CHECK (llround (opaque (0x1.fffffffffffffp52)) == 0x1fffffffffffff);
  CHECK (llround (opaque (0x1.00000001p53)) == 0x20000000200000);
  CHECK (llround (opaque (-2.5)) == -3 && llround (opaque (0.4)) == 0);
  CHECK (lround (opaque (1e18)) == 1000000000000000000);
}

FIX (tgamma, 5, "tgamma() and tgammaf() of an integer return a factorial")
{
  double factorial = 1;
  for (int i = 1; i <= 23; factorial *= i++)
    {
      CHECK (RETURNS (tgamma (opaque (i)), factorial, 0));
      CHECK (RETURNS (tgammaf (opaque (i)), (float) factorial, 0));
    }
  CHECK (RETURNS (tgamma (opaque (0.5)), 0x1.c5bf891b4ef6bp+0, 0));
  CHECK (RETURNS (tgammaf (opaque (0.5)), 0x1.c5bf8ap+0f, 0));
  CHECK (RETURNS (tgamma (INFINITY), INFINITY, 0));
  CHECK (RETURNS (tgammaf (INFINITY), INFINITY, 0));
}

FIX (tgamma_error, 5, "tgamma() returns NaN for negative integers")
{
  static const double poles[] = { -1, -2, -100, -1e10, -1e300, -INFINITY };
  for (size_t i = 0; i < sizeof poles / sizeof *poles; i++)
    {
      double x = opaque (poles[i]);
      feclearexcept (FE_ALL_EXCEPT);
      CHECK (RETURNS (tgamma (x), NAN, EDOM));
      CHECK (fetestexcept (FE_INVALID));
      feclearexcept (FE_ALL_EXCEPT);
      CHECK (RETURNS (tgammaf (x), NAN, EDOM));
      CHECK (fetestexcept (FE_INVALID));
    }
  CHECK (RETURNS (tgamma (opaque (0)), INFINITY, ERANGE));
  CHECK (RETURNS (tgamma (opaque (-0.0)), -INFINITY, ERANGE));
  CHECK (RETURNS (tgammaf (opaque (-0.0)), -INFINITY, ERANGE));
  CHECK (RETURNS (tgamma (opaque (172)), INFINITY, ERANGE));
  CHECK (RETURNS (tgamma (opaque (1e300)), INFINITY, ERANGE));
  CHECK (RETURNS (tgammaf (opaque (36)), INFINITY, ERANGE));
  CHECK (RETURNS (tgamma (opaque (-200.5)), -0.0, ERANGE));
  CHECK (RETURNS (tgamma (opaque (-2001.5)), 0, ERANGE));
  CHECK (RETURNS (tgammal (opaque (-2000.5)), -0.0L, ERANGE));
}

FIX (tgamma_range, 5, "tgamma() and tgammal() report overflows and underflows")
{
  static const struct
  {
    double x, result;
    int flag;
  } ranges[] =
    { { 172, INFINITY, FE_OVERFLOW }, { 1e300, INFINITY, FE_OVERFLOW },
      { -200.5, -0.0, FE_UNDERFLOW }, { -2001.5, 0, FE_UNDERFLOW } };
  for (size_t i = 0; i < sizeof ranges / sizeof *ranges; i++)
    {
      double x = opaque (ranges[i].x);
      feclearexcept (FE_ALL_EXCEPT);
      CHECK (RETURNS (tgamma (x), ranges[i].result, ERANGE));
      CHECK (fetestexcept (FE_OVERFLOW | FE_UNDERFLOW) == ranges[i].flag);
    }
  feclearexcept (FE_ALL_EXCEPT);
  CHECK (RETURNS (tgammal (opaque (1e300)), (long double) INFINITY, ERANGE));
  CHECK (fetestexcept (FE_OVERFLOW));

  /* These are subnormal. */
  errno = 0;
  CHECK (fabsl (tgammal (opaque (-1755.25)) / 1.97595e-4934L - 1) < 1e-5);
  CHECK (fabsl (tgammal (opaque (-1755.5)) / 2.15843e-4935L - 1) < 1e-5);
  CHECK (fabsl (tgammal (opaque (-1759.5)) / 2.25976e-4948L - 1) < 1e-2);
  CHECK (errno == 0);
}

FIX (sincos, 5, "sincos() returns the same as sin() and cos()")
{
  static const double numbers[] =
    { 0, -0.0, 0.5, M_PI, M_PI_2, -100, 1e5, 1e22, -DBL_MAX, 0x1p-1074 };
  for (size_t i = 0; i < sizeof numbers / sizeof *numbers; i++)
    {
      double x = opaque (numbers[i]), s, c;
      float sf, cf;
      sincos (x, &s, &c);
      CHECK (is_same (s, sin (opaque (x))) && is_same (c, cos (opaque (x))));
      sincosf (x, &sf, &cf);
      CHECK (is_same (sf, sinf (opaque (x))));
      CHECK (is_same (cf, cosf (opaque (x))));
    }
  double s, c;
  sincos (opaque (1e22), &s, &c);
  CHECK (fabs (s + 0.8522008497671888) < 1e-15);
  CHECK (fabs (c - 0.5232147853951389) < 1e-15);
}

/* Only development versions of Cygwin 3.7 had a bug there. */
TEST (expm1l, 5, "expm1l() doesn't lose precision close to 0")
{
  static const struct { long double x, result; } cases[]
    = { { 0.5L, 0.648721270700128146848651L },
	{ -0.5L, -0.393469340287366576396200L },
	{ 0.69L, 0.993715533243082328899646L },
	{ -0.69L, -0.498423930933944466082919L },
	{ 1e-10L, 1.00000000005000000000167e-10L },
	{ 0x1p-16445L, 0x1p-16445L }, { -0x1p-16382L, -0x1p-16382L },
	{ 1, 1.71828182845904523536029L } };
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++)
    {
      volatile long double x = cases[i].x;
      long double error = fabsl (expm1l (x) - cases[i].result);
      CHECK (error <= 2 * LDBL_EPSILON * fabsl (cases[i].result));
    }
}

static const int modes[] =
  { FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD };

/* Check nextafter() etc. for a type.  LEAST is the smallest number above 0. */
#define CHECK_NEXTAFTER(function, type, INFINITE, MAX, MIN, EPSILON, LEAST) \
  for (size_t i = 0; i < sizeof modes / sizeof *modes; i++) \
    { \
      volatile type max = MAX, min = MIN, least = LEAST, one = 1, zero = 0; \
      CHECK (fesetround (modes[i]) == 0); \
      feclearexcept (FE_ALL_EXCEPT); \
      CHECK (RETURNS (function (max, INFINITE), INFINITE, ERANGE)); \
      CHECK (RETURNS (function (-max, -INFINITE), -INFINITE, ERANGE)); \
      CHECK (fetestexcept (FE_OVERFLOW)); \
      feclearexcept (FE_ALL_EXCEPT); \
      CHECK (RETURNS (function (min, zero), MIN - LEAST, ERANGE)); \
      CHECK (fetestexcept (FE_UNDERFLOW)); \
      feclearexcept (FE_ALL_EXCEPT); \
      CHECK (RETURNS (function (least, zero), zero, ERANGE)); \
      CHECK (fetestexcept (FE_UNDERFLOW)); \
      feclearexcept (FE_ALL_EXCEPT); \
      CHECK (RETURNS (function (one, INFINITE), 1 + EPSILON, 0)); \
      CHECK (RETURNS (function (INFINITE, zero), MAX, 0)); \
      CHECK (RETURNS (function (one, one), one, 0)); \
      CHECK (!fetestexcept (FE_ALL_EXCEPT)); \
      CHECK (RETURNS (function (zero, -one), -LEAST, 0)); \
    }

FIX (nextafter, 5, "nextafter() reaches infinity, and reports range errors")
{
  CHECK_NEXTAFTER (nextafterf, float, INFINITY, FLT_MAX, FLT_MIN, FLT_EPSILON,
		   0x1p-149f);
  CHECK_NEXTAFTER (nexttowardf, float, INFINITY, FLT_MAX, FLT_MIN, FLT_EPSILON,
		   0x1p-149f);
  CHECK_NEXTAFTER (nextafter, double, INFINITY, DBL_MAX, DBL_MIN, DBL_EPSILON,
		   0x1p-1074);
  CHECK_NEXTAFTER (nexttoward, double, INFINITY, DBL_MAX, DBL_MIN, DBL_EPSILON,
		   0x1p-1074);
  CHECK_NEXTAFTER (nextafterl, long double, INFINITY, LDBL_MAX, LDBL_MIN,
		   LDBL_EPSILON, 0x1p-16445L);
}

/* What is different with another rounding mode or precision */
struct thirds
{
  double rounded;
  long double exact;
  int mode;
};

static void *
calculate_thirds (void *arg)
{
  struct thirds *thirds = arg;
  volatile long double one = 1;
  thirds->rounded = opaque (1) / 3;
  thirds->exact = one / 3;
  thirds->mode = fegetround ();
  return NULL;
}

static bool
are_same_thirds (const struct thirds *a, const struct thirds *b)
{
  return a->rounded == b->rounded && a->exact == b->exact && a->mode == b->mode;
}

FIX (thread_environment, 5, "a new thread calculates like the one before")
{
  struct thirds here = { 0 }, there = { 0 };
  for (size_t i = 0; i < sizeof modes / sizeof *modes; i++)
    {
      CHECK (fesetround (modes[i]) == 0);
      calculate_thirds (&here);
      CHECK (ends (start_thread (calculate_thirds, &there), 4000));
      CHECK (are_same_thirds (&here, &there));
    }
}

static sem_t calculated;

static void
calculate_thirds_later (union sigval value)
{
  calculate_thirds (value.sival_ptr);
  CHECK (sem_post (&calculated) == 0);
}

FIX (timer_environment, 5, "long double is precise in the thread of a timer")
{
  struct thirds here = { 0 }, there = { 0 };
  struct sigevent event = { .sigev_notify = SIGEV_THREAD,
			    .sigev_notify_function = calculate_thirds_later,
			    .sigev_value.sival_ptr = &there };
  struct itimerspec soon = { .it_value = milliseconds (1) };
  timer_t timer;
  CHECK (sem_init (&calculated, 0, 0) == 0);
  CHECK (timer_create (CLOCK_MONOTONIC, &event, &timer) == 0);
  CHECK (timer_settime (timer, 0, &soon, NULL) == 0);
  CHECK (sem_wait (&calculated) == 0);
  calculate_thirds (&here);
  CHECK (are_same_thirds (&here, &there));
}
