/* Reading /proc/cpuinfo must not change on which CPUs the process may run.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <sys/wait.h>

static unsigned long
mask (void)
{
  cpu_set_t set;
  CPU_ZERO (&set);
  sched_getaffinity (0, sizeof set, &set);
  return *(unsigned long *) &set;
}

/* On which CPUs does this thread run within a second? */
static void *
seen (void *arg)
{
  unsigned long cpus = 0;
  time_t end = time (NULL) + 2;
  while (time (NULL) < end)
    {
      cpus |= 1UL << sched_getcpu ();
      sched_yield ();
    }
  return (void *) cpus;
}

static void
test (const char *when)
{
  unsigned long m = mask (), t;
  pthread_t th[4];
  printf ("%s: %s sched_getaffinity() says %#lx, expected 0x2\n", m == 2 ? "ok" : "BUG", when, m);
  unsigned long all = 0;
  for (int i = 0; i < 4; i++)
    pthread_create (&th[i], NULL, seen, NULL);
  for (int i = 0; i < 4; i++)
    {
      pthread_join (th[i], (void **) &t);
      all |= t;
    }
  printf ("%s: %s new threads run on the CPUs %#lx, expected 0x2\n", all == 2 ? "ok" : "BUG", when, all);
  if (!fork ())
    {
      m = mask ();
      printf ("%s: %s sched_getaffinity() in a child says %#lx, expected 0x2\n", m == 2 ? "ok" : "BUG", when, m);
      _exit (0);
    }
  wait (NULL);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  cpu_set_t set;
  CPU_ZERO (&set);
  CPU_SET (1, &set);
  if (sched_setaffinity (0, sizeof set, &set))
    perror ("sched_setaffinity");
  test ("before reading /proc/cpuinfo,");
  char buf[100];
  int fd = open ("/proc/cpuinfo", O_RDONLY);
  read (fd, buf, sizeof buf);
  close (fd);
  test ("after reading /proc/cpuinfo,");
}
