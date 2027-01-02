/* sched_rr_get_interval() against the time slices that two busy threads really
   get on one CPU.  CC_ARGS=-luser32 */
#include <windows.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>

static double slices[2][2000];
static int n[2];

static void *
spin (void *arg)
{
  int me = (int) (long) arg;
  LARGE_INTEGER f, t, start;
  QueryPerformanceFrequency (&f);
  SetThreadAffinityMask (GetCurrentThread (), 1ULL << 13);
  Sleep (50);
  QueryPerformanceCounter (&start);
  LONGLONG prev = start.QuadPart, from = prev;
  do
    {
      QueryPerformanceCounter (&t);
      if (t.QuadPart - prev > f.QuadPart / 200)	/* another thread ran */
	{
	  if (n[me] < 2000)
	    slices[me][n[me]++] = (prev - from) * 1e3 / f.QuadPart;
	  from = t.QuadPart;
	}
      prev = t.QuadPart;
    }
  while (t.QuadPart - start.QuadPart < 3 * f.QuadPart);
  return 0;
}

static int
cmp (const void *a, const void *b)
{
  double x = *(double *) a, y = *(double *) b;
  return x < y ? -1 : x > y;
}

int
main (void)
{
  struct timespec ts;
  pthread_t t[2];
  DWORD v = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/proc/registry/HKEY_LOCAL_MACHINE/SYSTEM/CurrentControlSet/Control/PriorityControl/Win32PrioritySeparation", O_RDONLY);
  read (fd, &v, 4);
  if (v != 2 && v != 0x26)
    {
      printf ("Win32PrioritySeparation is 0x%x, not the default of 2\n", (unsigned) v);
      return 1;
    }
  sched_rr_get_interval (0, &ts);
  for (long i = 0; i < 2; i++)
    pthread_create (t + i, 0, spin, (void *) i);
  for (int i = 0; i < 2; i++)
    pthread_join (t[i], 0);
  qsort (slices[0], n[0], sizeof (double), cmp);
  double ms = slices[0][n[0] / 2];
  /* The function counts 10 ms for a clock tick, although it is 15.6 ms (FIXME) */
  printf ("%s: sched_rr_get_interval: %ld ms = %ld clock ticks, expected 20 ms = 2 ticks; measured: %.1f ms = %.1f ticks\n",
	  ts.tv_nsec == 20000000 ? "ok" : "BUG", ts.tv_nsec / 1000000,
	  ts.tv_nsec / 10000000, ms, ms / 15.625);
}
