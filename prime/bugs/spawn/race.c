/* system ("true") must not wait for a program that another thread has started
   with system(). Runs on Linux, too. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#define ROUNDS 40
static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static pthread_barrier_t bar;
static void *slow (void *a) { pthread_barrier_wait (&bar); system ("sleep 10"); return 0; }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  double worst = 0; int n = 0, late = 0;
  pthread_t t[ROUNDS];
  pthread_barrier_init (&bar, 0, 2);
  for (n = 0; n < ROUNDS && late < 2; n++)
    {
      pthread_create (&t[n], 0, slow, 0);
      pthread_barrier_wait (&bar);
      double a = now (); system ("true"); double d = now () - a;
      if (d > worst) worst = d;
      if (d > 5) late++;
    }
  printf ("%s %d of %d calls of system (\"true\") took more than 5 s, the longest %.1f s (expected: none)\n", late ? "BUG" : "ok ", late, n, worst);
  for (int i = 0; i < n; i++) pthread_join (t[i], 0);
  return 0;
}
