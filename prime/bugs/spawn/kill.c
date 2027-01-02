#include "run.h"
#include <time.h>
static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void h (int s) {}
static double k (void)
{
  pid_t me = getpid (); int st, pp[2]; double d = 0; pipe (pp);
  pid_t p = fork ();
  if (!p) { double a = now (); for (int i = 0; i < 10; i++) kill (me, SIGUSR1); d = (now () - a) * 100; write (pp[1], &d, sizeof d); _exit (0); }
  while (read (pp[0], &d, sizeof d) < 0); while (waitpid (p, &st, 0) < 0 && errno == EINTR); close (pp[0]); close (pp[1]);
  return d;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGUSR1, h);
  double a = k ();
  char *av[] = { "x", NULL };
  int r = execve ("/bin/true", av, (char **) 8);
  printf ("execve: %d, %s\n", r, strerror (errno));
  double b = k ();
  printf ("%s kill() from a child takes %.1f ms before and %.1f ms after the failed execve()\n", b > 10 * a && b > 50 ? "BUG" : "ok ", a, b);
  return 0;
}
