# Bugs found in winsup/cygwin/math/acoshl.c

[README.md](../README.md) explains this.

## acoshl(INFINITY) returns NaN and sets errno to EDOM instead of returning infinity

- Line 46, medium, ran on Windows.
- Problem: The code is in acosh.def.h, lines 63-67, which only acoshl.c includes. It treats positive infinity as a domain error, returns NaN and sets errno to EDOM. C, POSIX and glibc want +infinity without an error, and Cygwin's own acosh() and acoshf() do that.
- Example: acoshl (INFINITY) returns nan with errno 33 (EDOM); expected inf with errno unchanged
- Fix: In the FP_INFINITE branch of acosh.def.h, return x and don't set errno. mingw-w64, where the file is from, now returns INFINITY there, too.
- Run: `./run math-acoshl/infinity.c`
- Printed:

		BUG: acoshl (INFINITY) = nan, errno 33; expected inf, errno 0; acosh (INFINITY) = inf

## acoshl(x) for x just above 1 has only 10 to 15 correct digits

- Line 46, medium, ran on Windows.
- Problem: acosh.def.h, lines 72-73, calculates log (x + sqrt ((x + 1) * (x - 1))). If x is close to 1, the sum is rounded to a number near 1, which loses most digits of the small square root before log() sees it. The relative error reaches 6.5e-11, a billion units in the last place, and below about x = 1.0000001 the result can be less exact than that of acosh() with double.
- Example: acoshl (1 + DBL_EPSILON) returns 2.107342425539636254e-08; expected 2.107342425544701550e-08, which glibc returns. The relative error is 2.4e-12, that of acosh() for the same number 8.7e-17
- Fix: Use t = x - 1 and return `__fast_log1pl` (t + `__fast_sqrtl` (t * (t + 2))), as FreeBSD does below 2. In a Linux copy of the code with 20000 random numbers per power of two, this was within 3 units of glibc's result for x - 1 from 2^-63 to 2^32.
- Run: `./run math-acoshl/near1.c`
- Printed:

		BUG: acoshl (1 + DBL_EPSILON) = 2.107342425539636254e-08; expected 2.10734242554470155e-08; relative error 2.4e-12, that of acosh() is 8.7e-17

## acoshl(x) with x < 1 doesn't raise FE_INVALID

- Line 46, low, ran on Windows.
- Problem: For x < 1, acosh.def.h, line 61, returns a constant NaN and only sets errno. math_errhandling contains MATH_ERREXCEPT on Cygwin, so C and POSIX require that the floating-point exception FE_INVALID is raised as well. Programs that check fetestexcept() instead of errno don't notice the error, although it works with acosh() and acoshf().
- Example: feclearexcept (FE_ALL_EXCEPT); acoshl (0.5L); fetestexcept (FE_INVALID) returns 0; expected FE_INVALID, as on Linux
- Fix: Calculate the NaN at run time in a way that the compiler can't fold, e.g. return `__fast_sqrtl` (-1.0L), which is an asm statement, or call feraiseexcept (FE_INVALID).
- Also in: math/atanhl.c, math/log.def.h, math/sqrt.def.h, math/cos.def.h, math/sin.def.h
- Run: `./run math-acoshl/invalid.c`
- Printed:

		BUG: acoshl (0.5) = nan, FE_INVALID not raised; expected: raised; acosh (0.5): raised; math_errhandling & MATH_ERREXCEPT = 2

## acoshl(NAN) sets errno to EDOM

- Line 46, low, ran on Windows. The list has it at winsup/cygwin/math/expm1l.c:46, because [that file](../math-expm1l/bugs.md) has the same bug.
- Problem: acosh.def.h, line 55, sets errno to EDOM if the argument is a NaN. A NaN that is passed through isn't a domain error: glibc leaves errno alone, and so do Cygwin's acosh() and acoshf(). A program that checks errno after the call sees an error that didn't happen.
- Example: errno = 0; acoshl (NAN); then errno is 33 (EDOM); expected 0
- Fix: Delete the line errno = EDOM in the FP_NAN branch of acosh.def.h.
- Also in: math/cos.def.h, math/sin.def.h, math/exp.def.h, math/expm1.def.h, math/coshl.c, math/sinhl.c, math/tanhl.c
- Run: `./run math-acoshl/nan_errno.c`
- Printed:

		BUG: acoshl (NAN) = nan, errno 33; expected nan, errno 0; acosh (NAN) leaves errno 0

## What else was checked

acoshl.c only includes acosh.def.h, so all four fixes belong there; I checked every branch on Windows and compared special values and accuracy with glibc, and all four proof programs print ok on Linux. These suspicions were wrong: the switch to log(x) + ln 2 above 2^32 loses nothing, LDBL_MAX doesn't overflow, x = 1 gives 0, and from about x = 1.06 on the results are within 3 units in the last place. cacoshl() doesn't call acoshl(), so it isn't affected. The same_bug_in lists come from running one program over 26 long double functions and then reading their sources; nothing is left unsettled.
