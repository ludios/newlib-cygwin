/* A nonblocking socket with FIOASYNC: recv() must fail with EAGAIN if nothing is there */
#include "net.h"
int main (void)
{
  int p[2], on = 1, status;
  INIT;
  signal (SIGIO, SIG_IGN);
  tcp_pair (p);
  pid_t pid = fork ();
  if (!pid)
    {
      char c;
      fcntl (p[0], F_SETFL, O_NONBLOCK);
      if (ioctl (p[0], FIOASYNC, &on)) die ("FIOASYNC");
      ssize_t n = recv (p[0], &c, 1, 0);
      printf ("recv = %zd, %s\n", n, strerror (errno));
      _exit (0);
    }
  if (ended (pid, 5000, &status))
    return puts ("ok: recv() returns"), 0;
  kill (pid, SIGKILL);
  printf ("BUG: nonblocking recv() doesn't return within 5 s, expected EAGAIN; SIGKILL %s\n",
	  ended (pid, 3000, &status) ? "ends it" : "doesn't end it");
}
