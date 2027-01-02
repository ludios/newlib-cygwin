/* sched_getaffinity() with a set that is too small for all CPUs */
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

int
main (void)
{
  /* 1 byte is too small for more than 8 CPUs, as 8 bytes are for more than 64 */
  int bug;
  cpu_set_t set;
  setvbuf (stdout, NULL, _IONBF, 0);
  CPU_ZERO (&set);
  errno = 0;
  int r = sched_getaffinity (0, 1, &set);
  bug = r == 0;
  printf ("%s: sched_getaffinity with 1 byte for %ld CPUs: %d, %s, %d CPUs, expected -1, Invalid argument\n",
	  bug ? "BUG" : "ok", sysconf (_SC_NPROCESSORS_ONLN), r, strerror (errno), CPU_COUNT (&set));
  r = pthread_getaffinity_np (pthread_self (), 1, &set);
  printf ("%s: pthread_getaffinity_np with 1 byte: %d, %d CPUs, expected %d\n",
	  r ? "ok" : "BUG", r, CPU_COUNT (&set), EINVAL);
  CPU_ZERO (&set);
  CPU_SET (1, &set);
  r = sched_setaffinity (0, 1, &set);
  printf ("%s: sched_setaffinity with 1 byte for CPU 1: %d, %s, expected 0\n",
	  r ? "BUG" : "ok", r, r ? strerror (errno) : "");
  return bug;
}
