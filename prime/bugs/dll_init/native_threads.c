/* 40 threads call dlopen(), each for 8 different Windows DLLs. Sometimes one of
   the calls ends the process, with exit status 0. Stops at the first such
   failure, which usually takes seconds, or after 75 s. */
#include "dlltest.h"
#include <time.h>
#define THREADS 40
#define DLLS 8
#define RUNS 1000

static char names[THREADS][DLLS][64];
static pthread_barrier_t barrier;

static void *loader (void *arg)
{
  pthread_barrier_wait (&barrier);
  for (int i = 0; i < DLLS; ++i)
    if (!dlopen (((char (*)[64]) arg)[i], RTLD_NOW)) _exit (1);
  return NULL;
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("many", 0755);
  for (int t = 0; t < THREADS; ++t)
    for (int i = 0; i < DLLS; ++i)
      {
	sprintf (names[t][i], "./many/thread%d-%d.dll", t, i);
	copy ("/cygdrive/c/Windows/System32/version.dll", names[t][i]);
      }
  int died = 0, run;
  time_t end = time (NULL) + 75;
  for (run = 0; run < RUNS && !died && time (NULL) < end; ++run)
    {
      pid_t pid = fork ();
      if (pid == 0)
	{
	  pthread_t threads[THREADS];
	  pthread_barrier_init (&barrier, NULL, THREADS);
	  for (int t = 0; t < THREADS; ++t) pthread_create (&threads[t], NULL, loader, names[t]);
	  for (int t = 0; t < THREADS; ++t) pthread_join (threads[t], NULL);
	  _exit (42);
	}
      int status;
      waitpid (pid, &status, 0);
      died += status != 42 << 8;
    }
  printf ("%s: %d of %d processes died in dlopen(), expected 0\n", died ? "BUG" : "ok", died, run);
}
