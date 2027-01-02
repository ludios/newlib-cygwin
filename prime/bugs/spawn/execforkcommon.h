#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <time.h>
#include <sys/wait.h>
static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void *busy (void *a) { for (;;) { pid_t p = fork (); if (!p) _exit (0); waitpid (p, 0, 0); } return 0; }
/* Starts a process that calls system() in THREADS threads, and execs itself
   after a moment.  Then the new program waits a moment and returns 7. */
static pid_t start (int threads, int round, const char *wait)
{
  pid_t p = fork ();
  if (!p)
    {
      pthread_t t;
      for (int i = 0; i < threads; i++) pthread_create (&t, 0, busy, 0);
      usleep (200000 + rand () % 100000 + round * 7000);
      execl ("/proc/self/exe", "again", wait, "2", NULL);
      _exit (1);
    }
  return p;
}
#define AGAIN if (argc > 2) { usleep (atoi (argv[1]) * 1000); return 7; }
