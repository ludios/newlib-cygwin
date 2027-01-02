/* powl() sets errno to EDOM if an argument is a quiet NaN. */
#include <errno.h>
#include <math.h>
#include <stdio.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  volatile long double n = NAN, two = 2, r;
  volatile double dn = NAN, dtwo = 2, dr;
  errno = 0; r = powl (n, two); int e1 = errno;
  errno = 0; r = powl (two, n); int e2 = errno;
  errno = 0; dr = pow (dn, dtwo); int e3 = errno;
  printf ("%s: errno is %d after powl (NAN, 2), %d after powl (2, NAN); expected 0 (pow() sets %d)\n",
	  e1 || e2 ? "BUG" : "ok", e1, e2, e3);
}
