/* fork() fails while another thread is in munmap(). */
#include "common.h"
#include <pthread.h>

#define SIZE (192UL << 20)

static volatile int stop;

static void *
mapper (void *arg)
{
  while (!stop)
    {
      char *p = map (NULL, SIZE, RW, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
      for (size_t i = 0; i < SIZE; i += 4096)
	p[i] = 1;
      munmap (p, SIZE);
    }
  return NULL;
}

int
main ()
{
  pthread_t thread;
  int failed = 0, n;
  setup ();
  pthread_create (&thread, NULL, mapper, NULL);
  for (n = 0; n < 150 && failed < 3; n++)
    {
      pid_t pid = fork ();
      if (pid == 0)
	_exit (0);
      if (pid < 0)
	failed++;
      else
	waitpid (pid, NULL, 0);
      usleep (random () % 30000);
    }
  stop = 1;
  printf ("%s: %d of %d fork() calls failed, expected 0\n",
	  failed ? "BUG" : "ok", failed, n);
}
