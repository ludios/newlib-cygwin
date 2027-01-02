/* SIGTERM for a process that is just in exec() */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <sys/wait.h>
static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1) { sleep (20); return 0; }
  int lost = 0, fail = 0, n = 0, other = 0;
  double t0 = now ();
  while (now () < t0 + 25 && lost < 5)
    {
      pid_t p = fork ();
      if (!p) { execl ("/proc/self/exe", "killexec", "x", NULL); _exit (1); }
      double t = now () + (rand () % 3000) / 1e6;
      while (now () < t) ;
      int r = kill (p, SIGTERM), st = 0;
      n++;
      if (r) fail++;
      t = now () + 3;
      pid_t q;
      while (!(q = waitpid (p, &st, WNOHANG)) && now () < t) usleep (5000);
      if (!q) { lost++; kill (p, SIGKILL); waitpid (p, &st, 0); }
      else if (!WIFSIGNALED (st) || WTERMSIG (st) != SIGTERM) { other++; printf ("  status %x\n", st); }
    }
  printf ("%s: of %d processes that got SIGTERM during exec(), %d were still there after 3 s, %d ended with another status; kill() failed %d times (expected 0, 0, 0)\n", lost || other || fail ? "BUG" : "ok", n, lost, other, fail);
  return 0;
}
