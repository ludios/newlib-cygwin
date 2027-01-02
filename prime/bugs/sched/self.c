/* sched_setaffinity (0, ...) is for the calling thread on Linux, for the whole
   process in Cygwin: the usual "each worker pins itself" puts all on one CPU */
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

static pthread_barrier_t barrier;
static int cpu_of[2];

static void *
worker (void *arg)
{
  int me = (int) (long) arg;
  cpu_set_t set;
  CPU_ZERO (&set);
  CPU_SET (me + 1, &set);
  /* one after the other, so that there is no race */
  if (me == 1)
    pthread_barrier_wait (&barrier);
  if (sched_setaffinity (0, sizeof set, &set))
    printf ("sched_setaffinity: %s\n", strerror (errno));
  if (me == 0)
    pthread_barrier_wait (&barrier);
  pthread_barrier_wait (&barrier);
  usleep (20000);
  cpu_of[me] = sched_getcpu ();
  return NULL;
}

int
main (void)
{
  cpu_set_t set, before;
  pthread_t t[2];
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_barrier_init (&barrier, NULL, 2);
  pthread_getaffinity_np (pthread_self (), sizeof before, &before);

  /* The affinity of a thread isn't what sched_getaffinity (0) tells. */
  CPU_ZERO (&set);
  CPU_SET (3, &set);
  pthread_setaffinity_np (pthread_self (), sizeof set, &set);
  sched_getaffinity (0, sizeof set, &set);
  printf ("%s: thread may use 1 CPU, sched_getaffinity (0) finds %d\n",
	  CPU_COUNT (&set) == 1 ? "ok" : "BUG", CPU_COUNT (&set));
  pthread_setaffinity_np (pthread_self (), sizeof before, &before);

  for (long i = 0; i < 2; i++)
    pthread_create (t + i, NULL, worker, (void *) i);
  for (int i = 0; i < 2; i++)
    pthread_join (t[i], NULL);
  for (int i = 0; i < 2; i++)
    printf ("%s: worker %d pinned itself to CPU %d, runs on CPU %d\n",
	    cpu_of[i] == i + 1 ? "ok" : "BUG", i, i + 1, cpu_of[i]);
  pthread_getaffinity_np (pthread_self (), sizeof set, &set);
  printf ("%s: the main thread may use %d CPUs, expected %d\n",
	  CPU_COUNT (&set) == CPU_COUNT (&before) ? "ok" : "BUG", CPU_COUNT (&set), CPU_COUNT (&before));
}
