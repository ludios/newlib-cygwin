/* expm1l (NAN) sets errno to EDOM, although a NaN isn't a domain error.  */
#include <errno.h>
#include <math.h>
#include <stdio.h>

#define T(f) \
  do { errno = 0; r = f; e = errno; \
       printf ("%s: %s: errno = %d, expected 0\n", e ? "BUG" : "ok", #f, e); } while (0)

int
main (void)
{
  volatile long double r, n = NAN;
  int e;

  setvbuf (stdout, NULL, _IONBF, 0);
  T (expm1l (n));
  T (expm1 (n));	/* newlib's */
  puts ("The same in other files:");
  T (expl (n)); T (expl (INFINITY)); T (expl (-INFINITY)); T (exp2l (n));
  T (logl (n)); T (log2l (n)); T (log10l (n)); T (log1pl (n)); T (sqrtl (n));
  T (powl (n, 2)); T (sinl (n)); T (cosl (n)); T (tanl (n)); T (sinhl (n)); T (coshl (n)); T (tanhl (n));
  T (asinl (n)); T (acosl (n)); T (atanl (n)); T (asinhl (n)); T (acoshl (n)); T (atanhl (n)); T (cbrtl (n));
  T (erfl (n)); T (lgammal (n)); T (tgammal (n)); T (hypotl (n, 1)); T (fmodl (n, 1));
  return 0;
}
