/* A signal that arrives while waitpid() is about to wait gets stuck */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>
#include <sys/wait.h>

static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static volatile int got, go, back, rounds, stop;
static pthread_t mainthread;
static int kmax = 1, mmax = 30000;
static void h (int s) { got++; }
static void *killer (void *a)
{
  double t0 = now ();
  unsigned seed = 1;
  while (now () < t0 + 20)
    {
      while (!go) ;
      go = 0;
      for (volatile int i = rand_r (&seed) % kmax; i > 0; i--) ;
      while (!back)	/* the first signal may come before waitpid() */
	{
	  int old = got;
	  pthread_kill (mainthread, SIGUSR1);
	  double t = now ();
	  while (got == old && now () < t + 3) usleep (0);
	  if (got == old)
	    {
	      printf ("BUG: round %d: 3 s after pthread_kill(), the handler hasn't run, as waitpid() is still waiting\n", rounds);
	      _exit (0);
	    }
	  t = now ();
	  while (!back && now () < t + .0005) ;
	}
      back = 0;
      rounds++;
    }
  printf ("ok: %d rounds\n", rounds);
  _exit (0);
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 2) kmax = atoi (argv[1]), mmax = atoi (argv[2]);
  struct sigaction sa = { .sa_handler = h };
  sigaction (SIGUSR1, &sa, NULL);
  pid_t pid = fork ();
  if (!pid) { sleep (25); _exit (0); }
  mainthread = pthread_self ();
  pthread_t t;
  pthread_create (&t, NULL, killer, NULL);
  for (;;)
    {
      go = 1;
      for (volatile int i = rand () % mmax; i > 0; i--) ;
      int r = waitpid (pid, NULL, 0);
      if (r != -1 || errno != EINTR) { printf ("? waitpid returns %d\n", r); _exit (1); }
      back = 1;
      while (back) ;
    }
}
