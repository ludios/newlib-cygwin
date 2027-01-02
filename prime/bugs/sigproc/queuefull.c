/* More than 1024 blocked signals */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <sys/wait.h>
#include <sys/resource.h>

static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static double cpu (void) { struct timespec t; clock_gettime (CLOCK_PROCESS_CPUTIME_ID, &t); return t.tv_sec + t.tv_nsec / 1e9; }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct rlimit rl = { 1024, 1024 };
#ifdef RLIMIT_SIGPENDING
  setrlimit (RLIMIT_SIGPENDING, &rl);
#endif
  pid_t pid = fork ();
  if (!pid)
    {
      sigset_t s; sigemptyset (&s); sigaddset (&s, SIGRTMIN);
      sigprocmask (SIG_BLOCK, &s, NULL);
      alarm (60);
      double c0 = cpu (), t0 = now ();
      while (now () - t0 < 9) { double t = now () + .5; while (now () < t) usleep (10000); }
      printf ("child: CPU time used in %.1f s: %.2f s\n", now () - t0, cpu () - c0);
      for (;;) pause ();
    }
  usleep (500000);
  int i, r = 0, e = 0;
  double t0 = now ();
  for (i = 0; i < 1500; i++)
    {
      double t = now ();
      errno = 0;
      r = sigqueue (pid, SIGRTMIN, (union sigval) { .sival_int = i });
      e = errno;
      if (r) { printf ("sigqueue #%d returns %d, %s, after %.2f s (Linux: -1, EAGAIN, at once)\n", i, r, strerror (e), now () - t); break; }
    }
  printf ("sent %d signals in %.2f s\n", i, now () - t0);
  sleep (10);
  t0 = now ();
  errno = 0;
  r = kill (pid, SIGKILL);
  e = errno;
  printf ("kill (child, SIGKILL) returns %d, %s, after %.2f s\n", r, strerror (e), now () - t0);
  int st = -1;
  for (i = 0; i < 30 && !(r = waitpid (pid, &st, WNOHANG)); i++) usleep (100000);
  printf ("%s: 3 s after SIGKILL, waitpid (child, WNOHANG) returns %d, status %x (expected %d, status 9)\n", r == pid ? "ok" : "BUG", r, st, pid);
  return 0;
}
