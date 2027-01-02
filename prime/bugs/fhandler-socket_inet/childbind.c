/* A child process binds a socket of its parent */
#include "net.h"
int main (void)
{
  struct sockaddr_in a = loopback ();
  socklen_t len = sizeof a;
  INIT;
  int l = socket (AF_INET, SOCK_STREAM, 0);
  if (!fork ())
    _exit (bind (l, (struct sockaddr *) &a, sizeof a) != 0);
  wait (NULL);
  int g = getsockname (l, (struct sockaddr *) &a, &len), n = listen (l, 5);
  printf ("%s: getsockname() = %d, port %d; listen() = %d, %s; expected 0, a port, 0\n", a.sin_port && !n ? "ok" : "BUG",
	  g, ntohs (a.sin_port), n, n ? strerror (errno) : "");
}
