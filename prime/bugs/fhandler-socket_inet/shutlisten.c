/* A child waits in accept() on a socket of its parent, which calls shutdown() */
#include "net.h"
int main (void)
{
  struct sockaddr_in a;
  int status, l;
  INIT;
  l = server (SOCK_STREAM, &a);
  pid_t pid = fork ();
  if (!pid)
    {
      int fd = accept (l, NULL, NULL);
      printf ("accept = %d, %s\n", fd, strerror (errno));
      _exit (errno == EINVAL ? 0 : 1);
    }
  sleep (1);
  printf ("shutdown = %d\n", shutdown (l, SHUT_RDWR));
  if (ended (pid, 5000, &status))
    return puts (status ? "BUG: wrong error" : "ok: accept() fails with EINVAL"), 0;
  struct timespec t;
  clockid_t c;
  if (!clock_getcpuclockid (pid, &c) && !clock_gettime (c, &t))
    printf ("the child has used %ld.%03ld s of CPU time\n", (long) t.tv_sec, t.tv_nsec / 1000000);
  kill (pid, SIGKILL);
  printf ("BUG: accept() in the child doesn't return within 5 s, expected EINVAL; SIGKILL %s\n",
	  ended (pid, 3000, &status) ? "ends it" : "doesn't end it");
}
