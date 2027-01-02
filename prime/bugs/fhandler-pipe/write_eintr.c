#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
/* A process waits in write() for space in a pipe, and a slow reader reads one
   byte every 5 ms.  A signal without SA_RESTART arrives. */
static char big[1 << 20];
static volatile int sig;
static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static double when;
static void h (int s) { if (!sig++) when = now (); }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2], st; pipe (p);
  pid_t r = fork ();
  if (!r)
    {
      close (p[1]); char c; int i = 0;
      double end = now () + 2.5;
      while (read (p[0], &c, 1) == 1 && now () < end)
        { struct timespec t = { 0, 1000000 }; nanosleep (&t, 0); }
      /* now stop reading, but leave the pipe open */
      pause ();
    }
  close (p[0]);
  pid_t w = fork ();
  if (!w)
    {
      struct sigaction sa = { .sa_handler = h };
      sigaction (SIGALRM, &sa, NULL);
      alarm (1);
      ssize_t n = write (p[1], big, sizeof big);
      printf ("%s write() returned %zd, %.3f s after the signal; expected: a part, at once\n", now () - when < 1 ? "ok" : "BUG", n, now () - when);
      _exit (0);
    }
  int i;
  for (i = 0; i < 100 && waitpid (w, &st, WNOHANG) == 0; i++) usleep (100000);
  if (i == 100) { kill (w, SIGKILL); waitpid (w, &st, 0); printf ("BUG write() didn't return within 9 s after the signal\n"); }
  kill (r, SIGKILL); waitpid (r, &st, 0);
}
