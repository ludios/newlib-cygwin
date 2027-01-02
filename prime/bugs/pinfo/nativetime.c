// The CPU time of a native Windows program must be in the rusage of wait4() and in RUSAGE_CHILDREN.
#include <fcntl.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double sec (struct rusage *r) { return r->ru_utime.tv_sec + r->ru_utime.tv_usec / 1e6 + r->ru_stime.tv_sec + r->ru_stime.tv_usec / 1e6; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct timespec a, b;
  struct rusage r, c;
  int status;
  clock_gettime (CLOCK_MONOTONIC, &a);
  pid_t pid = fork ();
  if (!pid)
    {
      execl ("/cygdrive/c/Windows/System32/cmd.exe", "cmd", "/d", "/c", "for /l %i in (1,1,3000000) do @rem", NULL);
      _exit (1);
    }
  wait4 (pid, &status, 0, &r);
  clock_gettime (CLOCK_MONOTONIC, &b);
  getrusage (RUSAGE_CHILDREN, &c);
  double real = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
  printf ("%s a busy loop of cmd.exe for %.2f s (status %x): wait4() says %.3f s of CPU time, RUSAGE_CHILDREN %.3f s\n",
	  sec (&r) < real / 4 ? "BUG" : "ok", real, status, sec (&r), sec (&c));
  return 0;
}
