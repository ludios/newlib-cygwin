/* Each thread opens the same named semaphore, uses it as a lock, and closes
   it. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <sys/wait.h>

#define NAME "/wb-semthreads"
static volatile int errors, rounds;
static const char *volatile what = "";
static volatile int err;

static void *
fn (void *arg)
{
  for (int i = 0; i < 500 && !errors; i++)
    {
      struct timespec ts = { time (NULL) + 5, 0 };
      const char *w = NULL;
      sem_t *sem = sem_open (NAME, 0);
      if (sem == SEM_FAILED)
	w = "sem_open()";
      else if (sem_timedwait (sem, &ts))
	w = "sem_timedwait()";
      else if (sem_post (sem))
	w = "sem_post()";
      else if (sem_close (sem))
	w = "sem_close()";
      if (w && !errors)
	{
	  err = errno;
	  what = w;
	  errors++;
	}
      __atomic_add_fetch (&rounds, 1, __ATOMIC_SEQ_CST);
    }
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int keep = 1; keep >= 0; keep--)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  pthread_t t[4];
	  sem_unlink (NAME);
	  sem_t *sem = sem_open (NAME, O_CREAT, 0600, 1);
	  if (!keep)
	    sem_close (sem);
	  for (int i = 0; i < 4; i++)
	    pthread_create (&t[i], NULL, fn, NULL);
	  for (int i = 0; i < 4; i++)
	    pthread_join (t[i], NULL);
	  printf ("%s: 4 threads, %d rounds in which each opens the semaphore%s: %s %s, expected no error\n",
		  errors ? "BUG" : "ok", rounds, keep ? " that main() has open, too" : "", errors ? what : "no error",
		  errors ? strerror (err) : "");
	  exit (0);
	}
      int status;
      waitpid (pid, &status, 0);
      if (status)
	printf ("BUG: with 4 threads, the process ended with status %#x\n", status);
    }
  sem_unlink (NAME);
  return 0;
}
