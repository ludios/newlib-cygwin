/* The peer has called shutdown(SHUT_WR), but still reads (slowly).  A
   nonblocking send() must fail with EAGAIN once the buffers are full. */
#include "net.h"
int main (void)
{
  int p[2], status;
  INIT;
  tcp_pair (p);
  pid_t pid = fork ();
  if (!pid)
    {
      static char buf[65536];
      long sum = 0;
      ssize_t n;
      shutdown (p[1], SHUT_WR);
      while (read (p[0], buf, 1) != 0) ;	/* Wait for EOF */
      fcntl (p[0], F_SETFL, O_NONBLOCK);
      while ((n = send (p[0], buf, sizeof buf, 0)) > 0) sum += n;
      printf ("send: %s after %ld bytes\n", strerror (errno), sum);
      _exit (errno == EAGAIN ? 0 : 1);
    }
  if (ended (pid, 5000, &status))
    return puts (status ? "BUG: wrong error" : "ok: send() fails with EAGAIN"), 0;
  kill (pid, SIGKILL);
  printf ("BUG: nonblocking send() doesn't return within 5 s, expected EAGAIN; SIGKILL %s\n",
	  ended (pid, 3000, &status) ? "ends it" : "doesn't end it");
}
