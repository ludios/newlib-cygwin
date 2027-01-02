/* sem_init() in one thread while another one calls fork() */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int stop;

static void *
fn (void *arg)
{
  static sem_t sems[2000];
  while (!stop)
    {
      for (int i = 0; i < 2000; i++)
	sem_init (&sems[i], 0, 0);
      for (int i = 0; i < 2000; i++)
	sem_destroy (&sems[i]);
    }
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  int failed = 0, bad = 0, e = 0;
  pthread_create (&t, NULL, fn, NULL);
  for (int i = 0; i < 30; i++)
    {
      int status;
      pid_t pid = fork ();
      if (pid == 0)
	_exit (0);
      if (pid < 0)
	{
	  failed++;
	  e = errno;
	}
      else if (waitpid (pid, &status, 0) != pid || status)
	bad++;
    }
  stop = 1;
  pthread_join (t, NULL);
  printf ("%s: of 30 calls of fork(), %d failed (%s), and %d children ended with an error, expected 0 and 0\n",
	  failed || bad ? "BUG" : "ok", failed, e ? strerror (e) : "-", bad);
  _exit (0);
}
