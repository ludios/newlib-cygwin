/* If a signal can't be queued, sigqueue() must return -1 with EAGAIN at once. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <sys/wait.h>
#include <sys/resource.h>

int main (int argc, char **argv)
{
  int self = argc > 1;
  sigset_t set;
  setvbuf (stdout, NULL, _IONBF, 0);
#ifndef __CYGWIN__
  struct rlimit rl = { 1024, 1024 };
  setrlimit (RLIMIT_SIGPENDING, &rl);
#endif
  sigemptyset (&set);
  sigaddset (&set, SIGRTMIN);
  sigprocmask (SIG_BLOCK, &set, NULL);
  pid_t pid = self ? getpid () : fork ();
  if (pid == 0)
    for (;;)
      pause ();
  usleep (500000);
  struct timespec a, b;
  int i, r, e;
  double t;
  for (i = 0; i < 5000; i++)
    {
      union sigval v = { .sival_int = i };
      clock_gettime (CLOCK_MONOTONIC, &a);
      errno = 0;
      r = sigqueue (pid, SIGRTMIN, v);
      e = errno;
      clock_gettime (CLOCK_MONOTONIC, &b);
      t = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
      if (r != 0 || t > 0.9)
	break;
    }
  printf ("%s: after %d signals to %s, sigqueue() returned %d, errno %d after %.1f s, expected -1, EAGAIN (%d) at once\n",
	  r == -1 && e == EAGAIN && t < 1 ? "ok" : "BUG", i, self ? "itself" : "a child", r, e, t, EAGAIN);
  if (!self)
    kill (pid, SIGKILL);
  return 0;
}
