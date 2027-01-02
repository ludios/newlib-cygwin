/* In a thread made by pthread_create(), powl() only gets the 53 bits of a
   double right, because pthread_wrapper() in create_posix_thread.cc leaves the
   x87 in Windows' mode. */
#include <pthread.h>
#include <math.h>
#include <stdio.h>

static long double result, quotient;
static unsigned short cw;

static void *work (void *arg)
{
  volatile long double x = 3, y = 40, one = 1;
  asm volatile ("fnstcw %0" : "=m" (cw));
  result = powl (x, y);
  quotient = one / x;
  return NULL;
}

int main (void)
{
  pthread_t t;
  setvbuf (stdout, NULL, _IONBF, 0);
  work (NULL);
  printf ("main thread: powl (3, 40) = %.0Lf, 1/3 = %.20Lf, control word %#x\n", result, quotient, cw);
  pthread_create (&t, NULL, work, NULL);
  pthread_join (t, NULL);
  printf ("%s: in a thread, powl (3, 40) = %.0Lf, 1/3 = %.20Lf, control word %#x; expected 12157665459056928801, 0.33333333333333333334, 0x37f\n",
	  result == 12157665459056928801.0L ? "ok" : "BUG", result, quotient, cw);
}
