#include <signal.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>
static volatile int n;
static void h (int s) { n++; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct itimerval it = { { 0, 50000 }, { 0, 50000 } };
  signal (SIGALRM, h);
  setitimer (ITIMER_REAL, &it, NULL);
  time_t end = time (NULL) + 2;
  while (time (NULL) < end)
    for (volatile int i = 0; i < 10000000; i++)
      ;
  printf ("%d signals handled\n", n);
  return 0;
}
