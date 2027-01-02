# Bugs found in winsup/cygwin/math/powl.c

[README.md](../README.md) explains this.

## powl() and all other long double arithmetic has only double precision in pthreads

- Line 46, high, ran on Windows.
- Problem: Windows starts threads with the x87 set to 53-bit precision (control word 0x27f). dcrt0.cc calls fesetenv (FE_DFL_ENV) for the main thread, but pthread_wrapper() in create_posix_thread.cc doesn't do it for threads made by pthread_create(). So in each of these threads, every x87 operation of powl(), and of the program itself, is rounded to a double.
- Example: powl (3.0L, 40) in a thread returns 12157665459056928768. In the main thread and on Linux, it returns 12157665459056928801, which is exact. 1.0L / 3 in the thread is 0.33333333333333331483 instead of 0.33333333333333333334.
- Fix: Call fesetenv (FE_DFL_ENV) in pthread_wrapper() in winsup/cygwin/create_posix_thread.cc, before `_my_tls.init_thread()`. Tried. Better, let it set the environment of the thread that called pthread_create(), as on Linux.
- Run: `./run math-powl/thread.c`
- Printed:

		BUG: in a thread, powl (3, 40) = 12157665459056928768, 1/3 = 0.33333333333333331483, control word 0x27f; expected 12157665459056928801, 0.33333333333333333334, 0x37f

## powl() with a fractional exponent is off by up to about 13000 ulp

- Line 46, medium, ran on Windows.
- Problem: pow.def.h:220 calculates exp2l (y * log2l (x)) without any extra precision. The rounding error of the product is absolute in the exponent, so the result loses more bits the larger |y * log2 (x)| is, up to about 14 of 64. Even small exact results come out slightly too small, so converting them to an integer gives the wrong number.
- Example: (int) powl (100.0L, 1.5L) is 999, because powl() returns 999.99999999999999956. glibc's powl() and Cygwin's own pow() return exactly 1000. powl (10000, 0.75L) and powl (25, 1.5L) are also too small, and powl (3, 10000.5L) is off by 1797 ulp. In 40000 random calls, glibc was never off by more than 3 ulp.
- Fix: In pow.def.h, calculate log2(x) as a sum of a high and a low part with a table, multiply both by y, and give exp2 the integer and the fraction separately, as glibc's sysdeps/x86_64/fpu/e_powl.S does. newlib/libm/ld80/e_powl.c isn't a good replacement: it keeps intermediate results in static variables, so it isn't safe with threads.
- Run: `./run math-powl/fraction.c`
- Printed:

		BUG: powl (100, 1.5) = 999.99999999999999956, as int 999; expected 1000 (pow() gives 1000.00000000000000000)

## powl() with a large integer exponent is much less exact than pow()

- Line 46, medium, ran on Windows.
- Problem: For each integer y that fits into an int, pow.def.h:218 calls `__powil()`, which multiplies repeatedly with 64 bits. Each rounding error gets multiplied by the remaining exponent, so the relative error grows to about |y| * 2^-64, and up to 31 of 64 bits are wrong. For a negative y, powi.def.h:128 rounds 1/x first and then raises that to the power, which adds an avoidable error, e.g. for powers of 10.
- Example: powl (1 + 0x1p-30L, 0x1p30L) returns 2.71828182719316, which is off by 389342 ulp. The right value is 2.71828182719324662, and pow() with the same arguments returns 2.7182818271932465. powl (10, -20) is off by 10 ulp, and powl (10, -4900) by 2698 ulp. glibc is off by at most 1 ulp in all of these.
- Fix: Once the general path has extra precision (see the bug with fractional exponents), use `__powil()` only for small |y|, as glibc does. Independently of that, take the reciprocal of the result instead of that of x, unless the power overflows, as mingw-w64's current powi.def.h does.
- Run: `./run math-powl/integer.c`
- Printed:

		BUG: powl (1.0000000009313225746, 1073741824) = 2.7182818271931621958, off by 389342 ulp; expected 2.7182818271932466208; pow() 2.7182818271932465

## powl() never sets ERANGE, and poles and domain errors raise no exception flag

- Line 46, medium, ran on Windows.
- Problem: pow.def.h has no code that sets errno to ERANGE, so a program can't tell an overflow, an underflow to 0 or a pole from errno. For a pole (0 to a negative power) and for x < 0 with a fractional y, it returns the constants HUGE_VALL and -NAN, so FE_DIVBYZERO and FE_INVALID aren't raised either. Cygwin's `<math.h>` promises both ways in math_errhandling, and pow() does set errno.
- Example: errno = 0; powl (10, 5000) returns inf and errno stays 0; the same happens with powl (10, -5000) and powl (0, -1). Linux and Cygwin's pow() set ERANGE (34) for all three. fetestexcept (FE_DIVBYZERO) after powl (0, -1) and fetestexcept (FE_INVALID) after powl (-2, 0.5L) return 0, but not on Linux.
- Fix: For finite arguments, set errno to ERANGE if the result is infinite, or if it is 0 and x isn't. Return 1.0L / 0.0L with the right sign for poles and (x - x) / (x - x) for the domain error, so that the flags get raised.
- Also in: math/exp2l.S, math/log2l.S, math/log10l.S, math/log1pl.S, math/exp.def.h
- Run: `./run math-powl/errno.c`
- Printed:

		BUG: powl (0, -1) = inf, errno 0, FE_DIVBYZERO not set; expected errno 34 and the flag (pow() sets errno 34)

## powl() sets errno to EDOM if an argument is NaN

- Line 46, low, ran on Windows. The list has it at winsup/cygwin/math/expm1l.c:46, because [that file](../math-expm1l/bugs.md) has the same bug.
- Problem: pow.def.h:127 and 130 set errno to EDOM when x or y is a quiet NaN. That isn't a domain error: the NaN just gets passed on. glibc and Cygwin's own pow() leave errno alone, so a program that checks errno sees an error that didn't happen.
- Example: errno = 0; powl (NAN, 2); then errno is 33 (EDOM). On Linux, and after pow (NAN, 2) on Cygwin, it is 0. The same happens with powl (2, NAN).
- Fix: Delete the two assignments to errno, and return x + y.
- Also in: math/exp.def.h, math/expm1.def.h, math/sin.def.h, math/cos.def.h, math/acosh.def.h, math/sinhl.c, math/coshl.c, math/tanhl.c
- Run: `./run math-powl/nan.c`
- Printed:

		BUG: errno is 33 after powl (NAN, 2), 33 after powl (2, NAN); expected 0 (pow() sets 0)

## What else was checked

powl.c only includes pow.def.h (line 46), so I checked that, powi.def.h, exp2l.S, log2l.S and ldexpl.c, with 756 special cases compared with glibc and 40000 random calls compared with exact values. Suspicions that turned out wrong: the values for zeros, infinities, NaN and odd or even exponents are all right, results near overflow and underflow never become infinite or 0 by mistake, y = INT_MIN works, and signal handlers in the main thread and fork() keep the full precision. Outside my file, and so not in the list: any C program that calls exp10l() (run: ./run math-powl/exp10l.c) crashes with SIGSEGV, because newlib/libc/include/math.h:582 and 585 declare exp10l() and pow10l() as float (float) instead of long double (long double); I only ran exp10l(), upstream has the same header, and a fix needs the new header and a recompiled program. I didn't check signaling NaNs, and left out a wrong ERANGE for the smallest subnormal y with x = 0 or infinity as too rare.
