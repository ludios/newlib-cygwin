# Bugs found in winsup/cygwin/math/expm1l.c

[README.md](../README.md) explains this.

## expm1l() returns x / ln(2) instead of e^x - 1 if 0 < |x| < ln(2)

- Line 46, high, ran on Windows.
- Problem: expm1l.c only includes expm1.def.h, whose line 68 tests `_x86_64__` (one leading underscore) instead of `__x86_64__`. So the f2xm1 instruction is never compiled, and the function returns right after `x /= __FLT_LOGE2`. Every nonzero x with |x| < 0.6931 gives a silently wrong result, 44% too large for small x, and this is exactly the range for which expm1l() exists.
- Example: expm1l (0.5L) returns 0.7213475204444817, expected 0.6487212707001281. expm1l (1e-10L) returns 1.4426950408889634e-10, expected 1.00000000005e-10. expm1l (-0.5L) returns -0.72135, expected -0.39347. expm1() with double is right.
- Fix: In winsup/cygwin/math/expm1.def.h line 68, write `__x86_64__` instead of `_x86_64__`. With a DLL changed like that, 20000 random arguments differed from glibc by at most 3 units in the last place. Commit a1f347c0d5b8 (April 2026, for aarch64) added the faulty #if.
- Run: `./run math-expm1l/small.c`
- Printed:

		BUG: expm1l (0.5) = 0.7213475204444817, expected 0.64872127070012815 (expm1: 0.64872127070012819)

## expm1l() doesn't raise FE_OVERFLOW when it overflows, and once not even ERANGE

- Line 46, low, ran on Windows.
- Problem: For x > `__FLT_MAXLOG`, expl() in exp.def.h returns the constant HUGE_VALL without calculating anything, so no floating-point flag is set, although math_errhandling contains MATH_ERREXCEPT. For x equal to `__FLT_MAXLOG`, which is already slightly above ln(LDBL_MAX), the result is infinite, too, but errno stays 0, because the check is `>` and not `>=`. expm1l() passes both on.
- Example: feclearexcept (FE_ALL_EXCEPT); expm1l (12000.0L); fetestexcept (FE_OVERFLOW) returns 0, expected nonzero, as with glibc and with expm1(). expm1l (0xb.17217f7d1cf79acp+10L) returns inf with errno 0, expected ERANGE.
- Fix: In exp.def.h, compare with `x >= __FLT_MAXLOG`, and raise the flag by multiplying a volatile huge number with itself, as the fork already does in tgammal.c and nextafterl.c.
- Also in: math/exp.def.h, math/sinhl.c, math/coshl.c
- Run: `./run math-expm1l/overflow.c`
- Printed:

		BUG: expm1l (x) = inf, FE_OVERFLOW 0, errno 34, expected FE_OVERFLOW 1, errno 34

## expm1l() sets errno to EDOM for a NaN argument

- Line 46, low, ran on Windows.
- Problem: expm1.def.h sets errno to EDOM if x is a NaN. A NaN argument isn't a domain error in C and POSIX, and neither glibc nor newlib's own expm1() touches errno then. So a program that checks errno after the call reports an error that didn't happen.
- Example: errno = 0; expm1l (NAN); errno is 33 (EDOM), expected 0
- Fix: Remove `errno = EDOM;` from the FP_NAN branch of expm1.def.h. The same applies to the other files listed; exp.def.h also sets ERANGE for infinite arguments, which is wrong, too.
- Also in: math/exp.def.h, math/pow.def.h, math/sin.def.h, math/cos.def.h, math/sinhl.c, math/coshl.c, math/tanhl.c, math/acosh.def.h
- Run: `./run math-expm1l/nan_errno.c`
- Printed:

		BUG: expm1l (n): errno = 33, expected 0

## What else was checked

I read expm1l.c, expm1.def.h and the expl() it calls, disassembled the object, and compared about 20000 results, errno values and flags with glibc 2.44, with the real DLL and with one that has the corrected #if. For |x| >= ln(2), zeros and infinities the results are right within 2 units in the last place; the inexact flag also differs from glibc's for some arguments, which I don't count as a bug. By chance I found a crash that isn't in this file: newlib/libc/include/math.h (lines 582 and 585, also in upstream) declares exp10l() and pow10l() with float instead of long double, so exp10l (2) dies with SIGSEGV; ./run math-expm1l/exp10l.c shows it (pow10l() I only read). The files in same_bug_in for the two low bugs follow from running expl, powl, sinl, cosl, sinhl, coshl, tanhl and acoshl on Windows, but I didn't study those files.
