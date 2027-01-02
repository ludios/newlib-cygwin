/* Some processes close a named semaphore at the same time, and one of them
   calls sem_post () before.  Nobody has it open then.  The next one that opens
   it must find the value 1. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <semaphore.h>
#include <unistd.h>
#include <time.h>
#include <sys/mman.h>
#include <sys/wait.h>

#define NAME "/wb-lostpost"
static struct { int count, lost, rounds, wrong; } *shared;

static void
barrier (int procs, int *n)
{
  int target = ++*n * procs;
  __atomic_add_fetch (&shared->count, 1, __ATOMIC_SEQ_CST);
  while (__atomic_load_n (&shared->count, __ATOMIC_SEQ_CST) < target)
    sched_yield ();
}

int
main (int argc, char **argv)
{
  int procs = argc > 1 ? atoi (argv[1]) : 4, rounds = argc > 2 ? atoi (argv[2]) : 2000;
  time_t end = time (NULL) + 15;
  setvbuf (stdout, NULL, _IONBF, 0);
  shared = mmap (NULL, sizeof *shared, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  sem_unlink (NAME);
  sem_close (sem_open (NAME, O_CREAT, 0600, 0));
  for (int p = 0; p < procs; p++)
    if (fork () == 0)
      {
	int n = 0, value;
	srand (p);
	for (int r = 0; r < rounds && !shared->rounds; r++)
	  {
	    sem_t *sem = sem_open (NAME, 0);
	    barrier (procs, &n);
	    for (volatile int i = rand () % 20000; i; i--)
	      ;
	    if (p == 0)
	      sem_post (sem);
	    sem_close (sem);
	    barrier (procs, &n);
	    if (p == 0)
	      {
		sem = sem_open (NAME, 0);
		sem_getvalue (sem, &value);
		if (value == 1)
		  sem_wait (sem);
		else if (value == 0)
		  shared->lost++;
		else
		  shared->wrong++;
		sem_close (sem);
		if (r == rounds - 1 || time (NULL) >= end)
		  shared->rounds = r + 1;
	      }
	    barrier (procs, &n);
	  }
	_exit (0);
      }
  while (wait (NULL) > 0)
    ;
  printf ("%s: in %d of %d rounds, the sem_post() was lost (%d other wrong values), expected 0\n",
	  shared->lost || shared->wrong ? "BUG" : "ok", shared->lost, shared->rounds, shared->wrong);
  sem_unlink (NAME);
  return 0;
}
